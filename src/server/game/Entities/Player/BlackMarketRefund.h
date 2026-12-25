#ifndef TRINITY_CUSTOM_BLACK_MARKET_REFUND_H
#define TRINITY_CUSTOM_BLACK_MARKET_REFUND_H

#include "Config.h"
#include "DatabaseEnv.h"
#include "Log.h"
#include "StringFormat.h"
#include <limits>
#include <string>

// Called both by the world script and by mail expiry (which runs before OnStartup).
namespace BlackMarketRP
{
    constexpr uint32 TokenEntry = 823;

    inline uint32 RefundRealmId()
    {
        return sConfigMgr->GetIntDefault("RealmID", 0);
    }

    // Keep the production table and its existing unique keys. A secondary realm
    // must never overwrite a production bid with the same local auction ID.
    inline std::string Bids()
    {
        return RefundRealmId() == 1 ? "appdata.blackmarket_rp_bids" :
            Trinity::StringFormat("appdata.blackmarket_rp_bids_r{}", RefundRealmId());
    }

    inline bool Initialize()
    {
        if (!RefundRealmId())
            return false;

        QueryResult source = CharacterDatabase.Query(
            "SELECT COUNT(*) FROM information_schema.tables WHERE table_schema='appdata' "
            "AND table_name IN ('account_data','blackmarket_rp_bids') AND engine='InnoDB'");
        if (!source || source->Fetch()[0].GetUInt64() != 2)
            return false;

        if (RefundRealmId() != 1)
            CharacterDatabase.DirectExecute(Trinity::StringFormat(
                "CREATE TABLE IF NOT EXISTS {} LIKE appdata.blackmarket_rp_bids", Bids()).c_str());

        CharacterDatabase.DirectExecute(
            "CREATE TABLE IF NOT EXISTS appdata.blackmarket_refund_log ("
            "realm_id INT UNSIGNED NOT NULL, auction_id INT UNSIGNED NOT NULL, "
            "account_id INT UNSIGNED NOT NULL, character_guid INT UNSIGNED NOT NULL, "
            "character_name VARCHAR(64) NOT NULL DEFAULT '', token_guid BIGINT UNSIGNED NOT NULL, "
            "refund_rp BIGINT UNSIGNED NOT NULL, rp_before BIGINT UNSIGNED NULL, rp_after BIGINT UNSIGNED NULL, "
            "refund_type VARCHAR(16) NOT NULL, result VARCHAR(16) NOT NULL, reason VARCHAR(100) NOT NULL, "
            "created_at BIGINT UNSIGNED NOT NULL, updated_at BIGINT UNSIGNED NOT NULL, "
            "PRIMARY KEY (realm_id,auction_id,account_id), KEY ix_refund_token (realm_id,token_guid), "
            "KEY ix_refund_result (realm_id,result)) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4");
        CharacterDatabase.DirectExecute(
            "CREATE TABLE IF NOT EXISTS appdata.blackmarket_award_log ("
            "realm_id INT UNSIGNED NOT NULL, auction_id INT UNSIGNED NOT NULL, "
            "account_id INT UNSIGNED NOT NULL, character_guid INT UNSIGNED NOT NULL, "
            "item_guid BIGINT UNSIGNED NOT NULL, mail_id INT UNSIGNED NOT NULL, "
            "created_at BIGINT UNSIGNED NOT NULL, PRIMARY KEY(realm_id,auction_id)) ENGINE=InnoDB");

        // Never run a multi-table payment on a non-transactional table.
        std::string check = Trinity::StringFormat(
            "SELECT COUNT(*) FROM information_schema.tables WHERE table_schema='appdata' "
            "AND engine='InnoDB' AND table_name IN ('account_data','{}','blackmarket_refund_log','blackmarket_award_log')",
            Bids().substr(8));
        QueryResult r = CharacterDatabase.Query(check.c_str());
        if (!r || r->Fetch()[0].GetUInt64() != 4)
            return false;
        return bool(CharacterDatabase.PQuery(
            "SELECT index_name FROM information_schema.statistics WHERE table_schema='appdata' "
            "AND table_name='{}' AND non_unique=0 GROUP BY index_name "
            "HAVING COUNT(*)=2 AND SUM(column_name IN ('auction_id','account_id'))=2 LIMIT 1", Bids().substr(8)));
    }

    inline bool Ready()
    {
        static bool const ready = Initialize();
        return ready;
    }

    struct Refund
    {
        uint32 auction;
        uint32 account;
        uint32 character;
        uint32 amount;
        uint64 token;
    };

    // A review or pending row is never proof of payment. Only the guarded
    // multi-table UPDATE below can turn a pending row into a successful receipt.
    inline void Record(Refund const& r, char const* type, char const* result, char const* reason)
    {
        std::string sql = Trinity::StringFormat(
            "INSERT INTO appdata.blackmarket_refund_log "
            "(realm_id,auction_id,account_id,character_guid,character_name,token_guid,refund_rp,"
            "refund_type,result,reason,created_at,updated_at) "
            "VALUES ({},{},{},{},COALESCE((SELECT name FROM characters WHERE guid={} AND account={} LIMIT 1),''),"
            "{},{},'{}','{}','{}',UNIX_TIMESTAMP(),UNIX_TIMESTAMP()) "
            "ON DUPLICATE KEY UPDATE reason=IF(result IN ('SUCCESS','REVIEW'),reason,VALUES(reason)),"
            "updated_at=IF(result IN ('SUCCESS','REVIEW'),updated_at,UNIX_TIMESTAMP()),"
            "result=IF(result IN ('SUCCESS','REVIEW'),result,VALUES(result))",
            RefundRealmId(), r.auction, r.account, r.character, r.character, r.account,
            r.token, r.amount, type, result, reason);
        CharacterDatabase.DirectExecute(sql.c_str());
    }

    inline bool Credit(Refund const& r, char const* type, uint32& before, uint32& after)
    {
        if (!Ready() || !r.account || !r.auction || !r.amount)
            return false;

        Record(r, type, "PENDING", "Awaiting balance update");
        for (uint8 attempt = 0; attempt < 3; ++attempt)
        {
            QueryResult balance = CharacterDatabase.PQuery(
                "SELECT reg_point FROM appdata.account_data WHERE id={}", r.account);
            if (!balance)
                break;
            before = balance->Fetch()[0].GetUInt32();
            if (before > std::numeric_limits<uint32>::max() - r.amount)
                break;
            after = before + r.amount;

            // Explicit values avoid depending on MySQL assignment order. A retry
            // after a lost reply cannot add points twice, even on another thread.
            std::string sql = Trinity::StringFormat(
                "UPDATE {} b JOIN appdata.account_data a ON a.id=b.account_id "
                "JOIN appdata.blackmarket_refund_log l ON l.realm_id={} AND l.auction_id=b.auction_id "
                "AND l.account_id=b.account_id SET a.reg_point={}, b.status=3, b.updated_at=UNIX_TIMESTAMP(), "
                "l.rp_before={}, l.rp_after={}, l.refund_type='{}', l.result='SUCCESS', l.reason='', "
                "l.updated_at=UNIX_TIMESTAMP() WHERE b.auction_id={} AND b.account_id={} "
                "AND b.character_guid={} AND b.bid_rp={} AND b.token_item_guid={} AND b.status={} "
                "AND l.result='PENDING' AND l.refund_rp=b.bid_rp AND l.character_guid=b.character_guid "
                "AND l.token_guid=b.token_item_guid AND a.reg_point={}",
                Bids(), RefundRealmId(), after, before, after, type, r.auction, r.account,
                r.character, r.amount, r.token, r.token ? 2 : 0, before);
            if (CharacterDatabase.DirectExecuteAndCheckAffectedRows(sql.c_str(), 3))
                return true;

            // Confirm an already committed payment after an uncertain response.
            std::string verify = Trinity::StringFormat(
                "SELECT l.rp_before,l.rp_after FROM appdata.blackmarket_refund_log l JOIN {} b "
                "ON b.auction_id=l.auction_id AND b.account_id=l.account_id "
                "WHERE l.realm_id={} AND l.auction_id={} AND l.account_id={} AND l.token_guid={} "
                "AND l.refund_rp={} AND l.result='SUCCESS' AND b.status=3 AND b.token_item_guid=l.token_guid",
                Bids(), RefundRealmId(), r.auction, r.account, r.token, r.amount);
            if (QueryResult paid = CharacterDatabase.Query(verify.c_str()))
            {
                before = uint32(paid->Fetch()[0].GetUInt64());
                after = uint32(paid->Fetch()[1].GetUInt64());
                return true;
            }
        }
        Record(r, type, "FAILED", "Balance or bid guard failed");
        TC_LOG_ERROR("custom", "[BM] Refund not confirmed: realm={} auction={} account={} token={} amount={}",
            RefundRealmId(), r.auction, r.account, r.token, r.amount);
        return false;
    }

    inline bool FindToken(uint64 token, uint32 account, Refund& r)
    {
        if (!token || !account || !Ready())
            return false;

        std::string sql = Trinity::StringFormat(
            "SELECT auction_id,account_id,character_guid,bid_rp FROM {} "
            "WHERE token_item_guid={} AND status=2 AND bid_rp>0 LIMIT 2",
            Bids(), token);
        QueryResult rows = CharacterDatabase.Query(sql.c_str());
        if (!rows || rows->GetRowCount() != 1)
            return false;

        Field* f = rows->Fetch();
        if (f[1].GetUInt32() != account)
            return false;
        r = { f[0].GetUInt32(), f[1].GetUInt32(), f[2].GetUInt32(), f[3].GetUInt32(), token };
        return true;
    }

    inline bool SettleExpiredToken(uint32 mailId, uint32 receiver, uint64 token)
    {
        if (!Ready())
            return false;

        QueryResult owner = CharacterDatabase.PQuery(
            "SELECT c.account FROM mail m JOIN mail_items mi ON mi.mail_id=m.id "
            "JOIN characters c ON c.guid=m.receiver JOIN item_instance i ON i.guid=mi.item_guid "
            "WHERE m.id={} AND m.receiver={} AND mi.receiver=m.receiver AND m.expire_time<=UNIX_TIMESTAMP() "
            "AND mi.item_guid={} AND i.itemEntry={}", mailId, receiver, token, TokenEntry);
        if (!owner)
            return false;

        uint32 account = owner->Fetch()[0].GetUInt32();
        Refund r{};
        if (!FindToken(token, account, r))
        {
            // Recovery after a crash between payment and mail cleanup.
            return bool(CharacterDatabase.PQuery(
                "SELECT 1 FROM appdata.blackmarket_refund_log WHERE realm_id={} AND account_id={} "
                "AND token_guid={} AND result='SUCCESS' AND refund_type='EXPIRED' LIMIT 1",
                RefundRealmId(), account, token));
        }
        uint32 before = 0, after = 0;
        return Credit(r, "EXPIRED", before, after);
    }
}
#endif
