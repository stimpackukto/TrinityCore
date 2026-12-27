/*
 * Custom BlackMarket System
 * Current settlement: automatic account refunds; old RP tokens remain redeemable.
 *
 * Custom Update - 2026-06-24
 * - 입찰 성공 기준을 blackmarket_auction.current_bid / bidder_guid / bid_count 로 고정
 * - appdata.blackmarket_rp_bids 는 입찰 기록 / 유찰자 환급 추적용으로만 사용
 * - 경매 종료 시 낙찰품은 blackmarket_auction 기준으로 우편 발송
 * - 유찰자는 계정으로 RP 자동 환급, 우편으로 결과 안내
 *
 * Custom Update - 2026-07-03
 * - 테스트 서버(RealmID=2)는 서버 시작 2분 후 경매 시작
 * - 테스트 서버도 미정산 경매를 복구한 후 종료 처리
 * - 테스트 서버(RealmID=2)는 경매 영업/종료 시간을 2분으로 단축
 * - 테스트 서버(RealmID=2)는 앱 FCM 알림 발송 제외
 *
 * Custom Update - 2026-07-04
 * - 만료된 active 경매가 암시장 목록에 표시되지 않도록 end_time 조건 추가
 * - 유찰자 RP 환급 토큰 우편도 온라인 캐릭터에게 MailReceiver(Player*, guid) 방식으로 발송
 */

#include "ScriptMgr.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "Config.h"
#include "Containers.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "GameObject.h"
#include "Player.h"
#include "WorldSession.h"
#include "DatabaseEnv.h"
#include "GameTime.h"
#include "Chat.h"
#include "Group.h"
#include "Map.h"
#include "MapManager.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Mail.h"
#include "Item.h"
#include "ItemTemplate.h"
#include "Guild.h"
#include "GuildMgr.h"
#include "Pet.h"
#include "QuestDef.h"
#include "SharedDefines.h"
#include "MovementGenerator.h"
#include "DBCStores.h"
#include "AchievementMgr.h"
#include "World.h"
#include "Log.h"
#include "Random.h"
#include "StringFormat.h"
#include "Channel.h"
#include "ChannelMgr.h"
#include "BlackMarketRefund.h"
#include "CustomRP.h"

#include <unordered_map>
#include <unordered_set>
#include <array>
#include <string>
#include <sstream>
#include <algorithm>
#include <cmath>
#include <limits>
#include <cstdlib>

//암시장
// 암시장 (RP 기반, 단일 입찰로그 테이블 관리)

// ===== Config / Consts =====
static constexpr uint32 MIN_START_RP             = 10000;   // 최초 입찰 최소 RP
static constexpr uint32 MIN_INCREMENT_RP         = 100;     // 최소 인상 RP
static constexpr uint32 EXTEND_THRESHOLD_SEC     = 300;     // 종료 5분 이내
static constexpr uint32 EXTEND_ADD_SEC           = 300;     // 5분 연장
static constexpr uint8  EXTEND_MAX_COUNT         = 12;
static constexpr uint32 AUCTION_VISIBLE          = 12;
static constexpr uint32 SPAWN_DURATION_SEC       = 3600;    // 운영서버 영업시간 1시간
static constexpr uint32 BM_TEST_REALM_ID         = 2;       // 테스트 서버 RealmID
static constexpr uint32 BM_TEST_START_DELAY_SEC  = 120;     // 테스트 서버: 서버 시작 2분 후 경매 시작
static constexpr uint32 BM_TEST_DURATION_SEC     = 120;     // 테스트 서버: 경매 2분 후 종료
static constexpr uint32 BLACKMARKET_NPC_ENTRY    = 5000064;
static constexpr uint32 BM_BID_FEE_GOLD          = 100;     // 입찰 수수료(고정 100골드)
static constexpr uint64 BM_BID_FEE_COPPER        = uint64(BM_BID_FEE_GOLD) * GOLD;
static constexpr uint32 BM_GADGETZAN_PORTAL_ENTRY = 244606;
static constexpr uint32 BM_GADGETZAN_PORTAL_GUID  = 167115;
static constexpr uint32 BM_GADGETZAN_PORTAL_PHASE_ACTIVE = 1;
static constexpr uint32 BM_GADGETZAN_PORTAL_PHASE_HIDDEN = 2;

// 앱 아이템 샵 카테고리 ID
static constexpr std::array<uint32, 1> BM_CATEGORY_IDS = {
    7
};

// ===== Globals =====
static ObjectGuid s_BlackMarketNpcGuid;
static uint32     s_BlackMarketNpcMapId = 0;
static time_t     s_BlackMarketActiveUntil = 0;
static uint32     s_GadgetzanPortalPhase = 0;

static bool IsBlackMarketTestRealm()
{
    return sConfigMgr->GetIntDefault("RealmID", 0) == BM_TEST_REALM_ID;
}

static uint32 GetBlackMarketDurationSec()
{
    return IsBlackMarketTestRealm() ? BM_TEST_DURATION_SEC : SPAWN_DURATION_SEC;
}

static char const* GetBlackMarketDurationText()
{
    return IsBlackMarketTestRealm() ? "2분" : "1시간";
}

static bool IsBlackMarketActive()
{
    return s_BlackMarketActiveUntil > GameTime::GetGameTime();
}

static void SetGadgetzanPortalPhase(uint32 phase, bool force = false)
{
    if (!force && s_GadgetzanPortalPhase == phase)
        return;

    s_GadgetzanPortalPhase = phase;

    GameObjectData const* data = sObjectMgr->GetGameObjectData(BM_GADGETZAN_PORTAL_GUID);
    if (!data)
    {
        TC_LOG_ERROR("custom", "[BM] 가젯잔 포털 GameObjectData 없음: guid={}, entry={}",
                     BM_GADGETZAN_PORTAL_GUID, BM_GADGETZAN_PORTAL_ENTRY);
        return;
    }

    const_cast<GameObjectData*>(data)->phaseMask = phase;

    sMapMgr->DoForAllMapsWithMapId(
        data->mapId,
        [phase](Map* map) -> void
        {
            if (!map)
                return;

            auto bounds = Trinity::Containers::MapEqualRange(
                map->GetGameObjectBySpawnIdStore(),
                BM_GADGETZAN_PORTAL_GUID
            );

            for (auto const& pair : bounds)
            {
                GameObject* go = pair.second;
                if (!go)
                    continue;

                if (go->GetSpawnId() != BM_GADGETZAN_PORTAL_GUID)
                    continue;

                if (go->GetEntry() != BM_GADGETZAN_PORTAL_ENTRY)
                    continue;

                go->SetPhaseMask(phase, true);
                go->UpdateObjectVisibility();
            }
        }
    );

    TC_LOG_INFO("custom", "[BM] 가젯잔 포털 페이즈 변경: guid={}, entry={}, phase={}",
                BM_GADGETZAN_PORTAL_GUID, BM_GADGETZAN_PORTAL_ENTRY, phase);
}

static void SetBlackMarketActiveUntil(time_t activeUntil)
{
    s_BlackMarketActiveUntil = activeUntil;

    if (IsBlackMarketActive())
        SetGadgetzanPortalPhase(BM_GADGETZAN_PORTAL_PHASE_ACTIVE);
    else
        SetGadgetzanPortalPhase(BM_GADGETZAN_PORTAL_PHASE_HIDDEN);
}

static void UpdateBlackMarketPortalPhase()
{
    if (IsBlackMarketActive())
        SetGadgetzanPortalPhase(BM_GADGETZAN_PORTAL_PHASE_ACTIVE);
    else
        SetGadgetzanPortalPhase(BM_GADGETZAN_PORTAL_PHASE_HIDDEN);
}

static void DespawnBlackMarketNpc()
{
    // 암거상은 DB에 고정 스폰되어 있으므로 스크립트에서 소환/삭제하지 않는다.
    s_BlackMarketNpcGuid = ObjectGuid::Empty;
    s_BlackMarketNpcMapId = 0;
}

// ===== 유틸 =====
[[maybe_unused]] static std::string EscapeShell(std::string s)
{
    for (char& c : s)
        if (c == '\'' || c == '\"')
            c = ' ';

    return s;
}

[[maybe_unused]] static void WritePartyChatToFile(uint32, std::string const&, uint32, uint32, std::string const&)
{
    // no-op
}

[[maybe_unused]] static void RefreshBlackMarketMailIfOnline(uint32 receiverGuidLow, char const* reason)
{
    if (receiverGuidLow == 0)
        return;

    ObjectGuid receiverGuid = ObjectGuid::Create<HighGuid::Player>(receiverGuidLow);

    if (Player* receiver = ObjectAccessor::FindConnectedPlayer(receiverGuid))
    {
        receiver->UpdateNextMailTimeAndUnreads();
        receiver->SendNewMail();

        TC_LOG_INFO(
            "custom",
            "[BM] 접속 중 우편함 리프레시 패킷 발송: receiverGuid={}, reason={}",
            receiverGuidLow,
            reason ? reason : "unknown"
        );
    }
}

static bool s_BlackMarketReady = false;

// ============================================================================
//                       NPC: Auctioneer (Gossip & Bidding)
// ============================================================================
class npc_black_market_auctioneer : public CreatureScript
{
public:
    npc_black_market_auctioneer() : CreatureScript("npc_black_market_auctioneer") {}

    struct npc_black_market_auctioneerAI : public ScriptedAI
    {
        using GuidKey = uint64;
        std::unordered_map<GuidKey, uint32> g_AuctionSelections;

        static constexpr uint32 ACTION_BID_INPUT        = 999;
        static constexpr uint32 ACTION_EXCHANGE_MENU    = 900000001;
        static constexpr uint32 ACTION_EXCHANGE_INPUT   = 900000002;
        static constexpr uint32 GOLD_PER_RP             = 500;
        static constexpr uint32 COPPER_PER_GOLD         = 10000;

        npc_black_market_auctioneerAI(Creature* c) : ScriptedAI(c) {}

        static void SendEndTimeWhisper(Player* player, time_t endTime)
        {
            if (!player)
                return;

            tm* ti = localtime(&endTime);
            if (!ti)
                return;

            std::ostringstream timeStr;
            timeStr << (ti->tm_year + 1900) << "년 "
                    << (ti->tm_mon + 1)    << "월 "
                    << ti->tm_mday         << "일 "
                    << ti->tm_hour         << "시 "
                    << ti->tm_min          << "분";

            std::ostringstream msg;
            msg << "|cff00ff00[암시장알림]|r " << timeStr.str() << " 종료 예정입니다.";
            ChatHandler(player->GetSession()).SendSysMessage(msg.str().c_str());
        }

        bool OnGossipHello(Player* player) override
        {
            if (!player)
                return false;

            ClearGossipMenuFor(player);

            if (player->GetLevel() != 80)
            {
                player->GetSession()->SendNotification("80레벨만 입찰할 수 있습니다.");
                return true;
            }

            {
                std::string sql = Trinity::StringFormat(
                    "SELECT a.auction_id, a.item_id, i.name, i.ItemLevel, "
                    "       a.current_bid, IFNULL(ci.iconname,''), a.end_time, a.bid_count "
                    "FROM blackmarket_auction a "
                    "JOIN item_template i ON a.item_id = i.entry "
                    "LEFT JOIN appdata.data_wotlk_itemdisplayinfo ci ON i.displayid = ci.id "
                    "WHERE a.auction_status='active' "
                    "AND a.end_time > UNIX_TIMESTAMP() "
                    "ORDER BY a.auction_id ASC LIMIT {}",
                    AUCTION_VISIBLE
                );

                QueryResult result = WorldDatabase.Query(sql.c_str());
                if (!result)
                {
                    player->GetSession()->SendNotification("현재 진행 중인 경매가 없습니다.");
                }
                else
                {
                    {
                        Field* f = result->Fetch();
                        time_t endTime = time_t(f[6].GetUInt32());
                        SendEndTimeWhisper(player, endTime);
                    }

                    do
                    {
                        Field* f = result->Fetch();
                        uint32 auctionId    = f[0].GetUInt32();
                        uint32 itemID       = f[1].GetUInt32();
                        std::string name    = f[2].GetString();
                        uint32 itemLevel    = f[3].GetUInt32();
                        uint64 currentBidRP = f[4].GetUInt64();
                        std::string icon    = f[5].GetString();
                        uint32 bidCount     = f[7].GetUInt32();

                        std::ostringstream label;
                        label << "|TInterface\\Icons\\" << icon << ":30:30:-18:0|t "
                              << "[경매ID " << auctionId << "] [아이템ID " << itemID << "]\n"
                              << name << " (Lv" << itemLevel << ")\n현재 |cffff0000"
                              << currentBidRP << "|r RP, 입찰자 " << bidCount;

                        AddGossipItemFor(player, GOSSIP_ICON_DOT, label.str(), GOSSIP_SENDER_MAIN, auctionId);
                    } while (result->NextRow());
                }
            }

            {
                std::ostringstream exLabel;
                exLabel << "|TInterface\\Icons\\INV_Misc_Coin_01:30:30:-18:0|t "
                        << "골드를 RP로 환전하기 (1 RP = " << GOLD_PER_RP << "골드)";
                AddGossipItemFor(player, GOSSIP_ICON_INTERACT_1, exLabel.str(), GOSSIP_SENDER_MAIN, ACTION_EXCHANGE_MENU);
            }

            AddGossipItemFor(player, GOSSIP_ICON_DOT, "닫기", GOSSIP_SENDER_MAIN, 0);

            player->TalkedToCreature(me->GetEntry(), me->GetGUID());
            SendGossipMenuFor(player, player->GetGossipTextId(me), me->GetGUID());
            return true;
        }

        bool OnGossipSelect(Player* player, uint32 /*menuId*/, uint32 gossipListId) override
        {
            if (!player)
                return false;

            uint32 action = player->PlayerTalkClass->GetGossipOptionAction(gossipListId);
            ClearGossipMenuFor(player);

            if (action == 0)
                return OnGossipHello(player);

            if (action == ACTION_EXCHANGE_MENU)
            {
                std::ostringstream label;
                label << "환전할 RP 수량을 입력해주세요.\n"
                      << "1 RP당 " << GOLD_PER_RP << " 골드가 차감됩니다.\n"
                      << "(예: 10 입력 시 " << (GOLD_PER_RP * 10) << "골드 차감)";

                AddGossipItemFor(player, GOSSIP_ICON_MONEY_BAG, label.str(),
                                 GOSSIP_SENDER_MAIN, ACTION_EXCHANGE_INPUT, "", 0, true);
                AddGossipItemFor(player, GOSSIP_ICON_DOT, "뒤로가기", GOSSIP_SENDER_MAIN, 0);
                SendGossipMenuFor(player, 1, me->GetGUID());
                return true;
            }

            g_AuctionSelections[player->GetGUID().GetRawValue()] = action;

            std::ostringstream label;
            label << "[ID:" << action << "] 입찰 RP를 입력해주세요.\n"
                  << "시작금액은 " << MIN_START_RP << " RP 입니다.\n"
                  << "입찰 시 수수료로 골드 100이 차감됩니다.";

            AddGossipItemFor(player, GOSSIP_ICON_DOT, label.str(), GOSSIP_SENDER_MAIN, ACTION_BID_INPUT, "", 0, true);
            AddGossipItemFor(player, GOSSIP_ICON_DOT, "뒤로가기", GOSSIP_SENDER_MAIN, 0);
            SendGossipMenuFor(player, 1, me->GetGUID());
            return true;
        }

        bool OnGossipSelectCode(Player* player, uint32 /*menuId*/, uint32 gossipListId, char const* args) override
        {
            if (!player)
                return false;

            uint32 action = player->PlayerTalkClass->GetGossipOptionAction(gossipListId);
            ClearGossipMenuFor(player);

            if (action == ACTION_BID_INPUT)
            {
                if (!s_BlackMarketReady)
                {
                    player->GetSession()->SendNotification("암시장 정산 시스템을 확인 중입니다.");
                    CloseGossipMenuFor(player);
                    return true;
                }
                GuidKey key = player->GetGUID().GetRawValue();
                if (!g_AuctionSelections.count(key))
                {
                    player->GetSession()->SendNotification("세션이 만료되었거나 잘못된 접근입니다.");
                    return true;
                }

                uint64 bidRP = uint64(std::max<long long>(atoll(args ? args : "0"), 0));
                if (bidRP < MIN_START_RP)
                {
                    player->GetSession()->SendNotification("최소 10000 RP 이상만 입찰 가능합니다.");
                    CloseGossipMenuFor(player);
                    return true;
                }

                if (bidRP > uint64(std::numeric_limits<uint32>::max()))
                {
                    player->GetSession()->SendNotification("한 번에 너무 많은 RP를 입찰하려고 합니다.");
                    CloseGossipMenuFor(player);
                    return true;
                }

                uint32 auctionId = g_AuctionSelections[key];
                uint32 accountId = player->GetSession()->GetAccountId();
                uint32 guidLo    = player->GetGUID().GetCounter();

                uint32 oldBidRP = 0;
                {
                    std::string qOld = Trinity::StringFormat(
                        "SELECT bid_rp FROM {} WHERE auction_id={} AND account_id={} AND status=0",
                        BlackMarketRP::Bids(), auctionId, accountId
                    );

                    if (QueryResult rOld = CharacterDatabase.Query(qOld.c_str()))
                        oldBidRP = rOld->Fetch()[0].GetUInt32();
                }

                if (bidRP <= oldBidRP)
                {
                    player->GetSession()->SendNotification("이전 입찰 RP보다 더 높게 입력해야 합니다.");
                    CloseGossipMenuFor(player);
                    return true;
                }

                uint32 needRP = uint32(bidRP - oldBidRP);

                uint32 curAccountRP = 0;
                {
                    std::string qRP = Trinity::StringFormat(
                        "SELECT reg_point FROM appdata.account_data WHERE id={}",
                        accountId
                    );

                    if (QueryResult rRP = CharacterDatabase.Query(qRP.c_str()))
                    {
                        curAccountRP = rRP->Fetch()[0].GetUInt32();
                        if (curAccountRP < needRP)
                        {
                            player->GetSession()->SendNotification("보유 RP가 부족합니다.");
                            CloseGossipMenuFor(player);
                            return true;
                        }
                    }
                    else
                    {
                        player->GetSession()->SendNotification("RP 정보를 조회할 수 없습니다.");
                        CloseGossipMenuFor(player);
                        return true;
                    }
                }

                if (player->GetMoney() < BM_BID_FEE_COPPER)
                {
                    player->GetSession()->SendNotification("입찰 수수료 100골드가 부족합니다.");
                    CloseGossipMenuFor(player);
                    return true;
                }

                uint64 curBid = 0;
                uint64 startRP = MIN_START_RP;
                uint64 minIncRP = MIN_INCREMENT_RP;
                uint32 oldBidderGuid = 0;
                uint32 oldBidCount = 0;
                uint32 oldEndTime = 0;
                uint32 oldExtendCount = 0;
                uint32 oldBidderAccountId = 0;

                {
                    std::string sqlInfo = Trinity::StringFormat(
                        "SELECT current_bid, start_price, IFNULL(min_increment,0), "
                        "       IFNULL(bidder_guid,0), IFNULL(bid_count,0), end_time, IFNULL(extend_count,0) "
                        "FROM blackmarket_auction "
                        "WHERE auction_id={} AND auction_status='active' AND end_time > UNIX_TIMESTAMP()",
                        auctionId
                    );

                    QueryResult rInfo = WorldDatabase.Query(sqlInfo.c_str());
                    if (!rInfo)
                    {
                        player->GetSession()->SendNotification("유효하지 않은 경매입니다.");
                        CloseGossipMenuFor(player);
                        return true;
                    }

                    Field* fi = rInfo->Fetch();
                    curBid         = fi[0].GetUInt64();
                    startRP        = fi[1].GetUInt64();
                    minIncRP       = fi[2].GetUInt64();
                    oldBidderGuid  = fi[3].GetUInt32();
                    oldBidCount    = fi[4].GetUInt32();
                    oldEndTime     = fi[5].GetUInt32();
                    oldExtendCount = fi[6].GetUInt32();

                    if (startRP == 0)
                        startRP = MIN_START_RP;

                    if (minIncRP == 0)
                        minIncRP = MIN_INCREMENT_RP;
                }

                if (bidRP < startRP)
                {
                    player->GetSession()->SendNotification("시작 RP 이상만 입찰 가능합니다.");
                    CloseGossipMenuFor(player);
                    return true;
                }

                if (bidRP <= curBid)
                {
                    player->GetSession()->SendNotification("현재 입찰 RP보다 높아야 합니다.");
                    CloseGossipMenuFor(player);
                    return true;
                }

                if (bidRP < curBid + minIncRP)
                {
                    player->GetSession()->SendNotification("현재가보다 최소 100 RP 이상 입찰하셔야 합니다.");
                    CloseGossipMenuFor(player);
                    return true;
                }

                if (curBid > 0 && oldBidderGuid != 0 && oldBidderGuid != guidLo)
                {
                    std::string qOldBidderAccount = Trinity::StringFormat(
                        "SELECT account FROM characters WHERE guid={} LIMIT 1",
                        oldBidderGuid
                    );

                    if (QueryResult rOldBidderAccount = CharacterDatabase.Query(qOldBidderAccount.c_str()))
                        oldBidderAccountId = rOldBidderAccount->Fetch()[0].GetUInt32();
                }

                uint32 nowTs = uint32(GameTime::GetGameTime());

                uint32 newEndTime = oldEndTime;
                uint32 newExtendCount = oldExtendCount;
                if (oldEndTime > nowTs &&
                    (oldEndTime - nowTs) <= EXTEND_THRESHOLD_SEC &&
                    oldExtendCount < EXTEND_MAX_COUNT)
                {
                    newEndTime = oldEndTime + EXTEND_ADD_SEC;
                    newExtendCount = oldExtendCount + 1;
                }

                // Do not mix an in-flight legacy test auction with a new realm's
                // empty bid table. The old shared rows require manual attribution.
                if (curBid && !WorldDatabase.PQuery(
                    "SELECT 1 FROM {} WHERE auction_id={} AND character_guid={} AND bid_rp={} AND status=0",
                    BlackMarketRP::Bids(), auctionId, oldBidderGuid, curBid))
                {
                    player->GetSession()->SendNotification("기존 입찰 내역 확인이 필요하여 입찰을 중단했습니다.");
                    CloseGossipMenuFor(player);
                    return true;
                }

                // Reserve an empty slot without debiting RP. A rejected first bid
                // can leave a zero row, which never qualifies for settlement.
                std::string reserve = Trinity::StringFormat(
                    "INSERT INTO {} (auction_id,account_id,character_guid,bid_rp,created_at,updated_at,status,token_item_guid) "
                    "VALUES ({},{},{},0,{},{},0,0) ON DUPLICATE KEY UPDATE account_id=account_id",
                    BlackMarketRP::Bids(), auctionId, accountId, guidLo, nowTs, nowTs);
                WorldDatabase.DirectExecute(reserve.c_str());

                // The world and appdata schemas already share this connection.
                // Commit the auction, the account debit and the bid together.
                std::string place = Trinity::StringFormat(
                    "UPDATE blackmarket_auction w JOIN {} b ON b.auction_id=w.auction_id "
                    "JOIN appdata.account_data a ON a.id=b.account_id "
                    "SET w.current_bid={},w.bidder_guid={},w.bid_count=IFNULL(w.bid_count,0)+1,"
                    "w.end_time={},w.extend_count={},a.reg_point=a.reg_point-{},"
                    "b.bid_rp={},b.character_guid={},b.updated_at={} "
                    "WHERE w.auction_id={} AND w.auction_status='active' AND w.end_time>UNIX_TIMESTAMP() "
                    "AND w.current_bid={} AND IFNULL(w.bidder_guid,0)={} AND IFNULL(w.bid_count,0)={} "
                    "AND w.end_time={} AND IFNULL(w.extend_count,0)={} "
                    "AND b.account_id={} AND b.bid_rp={} AND b.status=0 AND b.token_item_guid=0 "
                    "AND a.reg_point>={}",
                    BlackMarketRP::Bids(), bidRP, guidLo, newEndTime, newExtendCount, needRP,
                    bidRP, guidLo, nowTs, auctionId, curBid, oldBidderGuid, oldBidCount,
                    oldEndTime, oldExtendCount, accountId, oldBidRP, needRP);
                if (!WorldDatabase.DirectExecuteAndCheckAffectedRows(place.c_str(), 3))
                {
                    player->GetSession()->SendNotification("입찰을 확인하지 못했습니다. 현재 입찰가와 RP 잔액을 확인해주세요.");
                    CloseGossipMenuFor(player);
                    return true;
                }

                if (newEndTime > oldEndTime && time_t(newEndTime) > s_BlackMarketActiveUntil)
                {
                    SetBlackMarketActiveUntil(time_t(newEndTime));
                }

                if (!IsBlackMarketTestRealm() && oldBidderAccountId != 0 && oldBidderAccountId != accountId)
                {
                    SendFcmCategory(
                        9,
                        "blackmarket",
                        "[암시장] 상위 입찰 발생",
                        Trinity::StringFormat(
                            "입찰 중인 암시장 경매에 더 높은 입찰이 들어왔습니다.\n경매ID: {}\n기존 입찰: {} RP\n현재 입찰: {} RP",
                            auctionId,
                            static_cast<uint64_t>(curBid),
                            static_cast<uint64_t>(bidRP)
                        ),
                        oldBidderAccountId
                    );
                }

                player->ModifyMoney(-int32(BM_BID_FEE_COPPER));

                ChatHandler(player->GetSession()).SendSysMessage("입찰 수수료 100골드가 지불되었습니다.");

                std::string announce = Trinity::StringFormat("|cffABD473[암시장알림]|r {} RP 입찰!", bidRP);
                sWorld->SendServerMessage(SERVER_MSG_STRING, announce.c_str(), 0);

                CloseGossipMenuFor(player);
                return true;
            }

            if (action == ACTION_EXCHANGE_INPUT)
            {
                uint32 accountId = player->GetSession()->GetAccountId();

                uint64 wantRP = uint64(std::max<long long>(atoll(args ? args : "0"), 0));
                if (wantRP == 0)
                {
                    player->GetSession()->SendNotification("1 이상의 RP를 입력해주세요.");
                    CloseGossipMenuFor(player);
                    return true;
                }

                uint64 needGold = wantRP * GOLD_PER_RP;
                uint64 needCopper = needGold * COPPER_PER_GOLD;

                if (needCopper > uint64(std::numeric_limits<int32>::max()))
                {
                    player->GetSession()->SendNotification("한 번에 너무 많은 RP를 환전하려고 합니다.");
                    CloseGossipMenuFor(player);
                    return true;
                }

                uint64 curCopper = player->GetMoney();
                if (curCopper < needCopper)
                {
                    player->GetSession()->SendNotification("환전에 필요한 골드가 부족합니다.");
                    CloseGossipMenuFor(player);
                    return true;
                }

                player->ModifyMoney(-int32(needCopper));

                {
                    std::string updRP = Trinity::StringFormat(
                        "UPDATE appdata.account_data SET reg_point = reg_point + {} WHERE id={}",
                        static_cast<uint32>(wantRP),
                        accountId
                    );

                    CharacterDatabase.Execute(updRP.c_str());
                }

                std::ostringstream msg;
                msg << "골드 " << needGold << "을(를) 사용하여 "
                    << wantRP << " RP로 환전되었습니다.";
                ChatHandler(player->GetSession()).SendSysMessage(msg.str().c_str());

                CloseGossipMenuFor(player);
                return true;
            }

            return false;
        }
    };

    CreatureAI* GetAI(Creature* c) const override
    {
        return new npc_black_market_auctioneerAI(c);
    }
};

// ============================================================================
//                           Scheduler: Close auctions
// ============================================================================
static constexpr uint32 BM_AUCTION_MAIL_SENDER_ID = 7;
static constexpr uint32 BM_AUCTION_MAIL_WON       = 1;

static Player* FindBlackMarketMailReceiver(uint32 receiverGuidLow)
{
    if (receiverGuidLow == 0)
        return nullptr;

    ObjectGuid receiverGuid = ObjectGuid::Create<HighGuid::Player>(receiverGuidLow);
    return ObjectAccessor::FindConnectedPlayer(receiverGuid);
}

static std::string BuildBlackMarketAuctionMailSubject(
    uint32 itemEntry,
    int32 randomPropertyId,
    uint32 response,
    uint32 auctionId,
    uint32 itemCount
)
{
    return Trinity::StringFormat(
        "{}:{}:{}:{}:{}",
        itemEntry,
        randomPropertyId,
        response,
        auctionId,
        itemCount
    );
}

static std::string BuildBlackMarketAuctionWonMailBody(uint64 bidRP)
{
    return Trinity::StringFormat(
        "{}:{}:{}",
        uint64(0),
        static_cast<uint64_t>(bidRP),
        uint32(0)
    );
}

static void AuditBlackMarketBids()
{
    using namespace BlackMarketRP;
    std::string sql = Trinity::StringFormat(
        "SELECT b.auction_id,b.account_id,b.character_guid,b.bid_rp,b.token_item_guid,b.status,"
        "(SELECT COUNT(*) FROM {} t WHERE t.token_item_guid=b.token_item_guid AND t.status=2) AS tokens "
        "FROM {} b LEFT JOIN item_instance i ON i.guid=b.token_item_guid AND i.itemEntry={} "
        "WHERE (b.status=2 AND (i.guid IS NULL OR b.token_item_guid=0 OR "
        "(SELECT COUNT(*) FROM {} d WHERE d.token_item_guid=b.token_item_guid AND d.status=2)>1)) "
        "OR (b.status=0 AND b.bid_rp>0)", Bids(), Bids(), TokenEntry, Bids());
    if (QueryResult rows = CharacterDatabase.Query(sql.c_str()))
    {
        do
        {
            Field* f = rows->Fetch();
            Refund r{ f[0].GetUInt32(), f[1].GetUInt32(), f[2].GetUInt32(), f[3].GetUInt32(), f[4].GetUInt64() };
            bool const token = f[5].GetUInt8() == 2;
            if (!token && WorldDatabase.PQuery(
                "SELECT 1 FROM blackmarket_auction WHERE auction_id={} AND auction_status='active'", r.auction))
                continue;

            char const* reason = token ? (f[6].GetUInt64() > 1 ? "Duplicate token link" : "Missing token")
                                       : "Closed or missing auction with unsettled bid";
            Record(r, "RECOVERY", "REVIEW", reason);
            TC_LOG_ERROR("custom", "[BM] Review only: realm={} auction={} account={} token={} amount={} reason={}",
                RefundRealmId(), r.auction, r.account, r.token, r.amount, reason);
        } while (rows->NextRow());
    }
}

// Verify the exact mail before publishing it to the online player's mail cache.
static bool CommitBlackMarketMail(CharacterDatabaseTransaction& trans, uint32 mailId, uint32 receiver)
{
    CharacterDatabase.DirectCommitTransaction(trans);
    return bool(CharacterDatabase.PQuery("SELECT 1 FROM mail WHERE id={} AND receiver={}", mailId, receiver));
}

static void SendRefundNotice(BlackMarketRP::Refund const& r, uint32 before, uint32 after)
{
    if (!CharacterDatabase.PQuery("SELECT 1 FROM characters WHERE guid={} AND account={}", r.character, r.account))
        return;

    Player* player = FindBlackMarketMailReceiver(r.character);
    auto trans = CharacterDatabase.BeginTransaction();
    std::string body = Trinity::StringFormat(
        "암시장 경매 #{} 입찰금 {} RP가 계정에 자동 환급되었습니다.\n환급 전 {} RP / 환급 후 {} RP",
        r.auction, r.amount, before, after);
    bool delivered = false;
    MailDraft("[암시장] 입찰금 자동 환급", body).SendMailTo(trans,
        MailReceiver(player, r.character), MailSender(MAIL_CREATURE, BLACKMARKET_NPC_ENTRY),
        MAIL_CHECK_MASK_COPIED, 0, [&](uint32 mailId)
        {
            delivered = CommitBlackMarketMail(trans, mailId, r.character);
            return delivered;
        });
    if (!delivered)
        TC_LOG_ERROR("custom", "[BM] Refund paid, notice mail not confirmed: auction={} account={}", r.auction, r.account);
    if (player)
    {
        if (delivered)
            player->SendNewMail();
        player->GetSession()->SendNotification("[암시장] %u RP 자동 환급 (잔액 %u → %u RP)", r.amount, before, after);
    }
}

static bool DeliverBlackMarketWinner(uint32 auction, uint32 entry, uint32 guid, uint32 account, uint64 amount)
{
    using namespace BlackMarketRP;
    // The award receipt is written in the same transaction as the item and mail.
    // It survives collection or expiry of the mail and prevents a second award.
    if (CharacterDatabase.PQuery(
        "SELECT 1 FROM appdata.blackmarket_award_log WHERE realm_id={} AND auction_id={} "
        "AND account_id={} AND character_guid={}", RefundRealmId(), auction, account, guid))
        return true;

    ItemTemplate const* proto = sObjectMgr->GetItemTemplate(entry);
    if (!proto)
        return false;
    Item* item = Item::CreateItem(entry, 1, nullptr);
    if (!item)
        return false;

    Player* player = FindBlackMarketMailReceiver(guid);
    uint64 itemGuid = item->GetGUID().GetCounter();
    auto trans = CharacterDatabase.BeginTransaction();
    item->SetBinding(false);
    item->SaveToDB(trans);
    bool delivered = false;
    MailDraft(BuildBlackMarketAuctionMailSubject(entry, item->GetItemRandomPropertyId(),
        BM_AUCTION_MAIL_WON, auction, item->GetCount()), BuildBlackMarketAuctionWonMailBody(amount))
        .AddItem(item).SendMailTo(trans, MailReceiver(player, guid),
            MailSender(MAIL_AUCTION, BM_AUCTION_MAIL_SENDER_ID), MAIL_CHECK_MASK_COPIED, 0,
            [&](uint32 mailId)
            {
                trans->PAppend("INSERT INTO appdata.blackmarket_award_log "
                    "(realm_id,auction_id,account_id,character_guid,item_guid,mail_id,created_at) "
                    "VALUES ({},{},{},{},{},{},UNIX_TIMESTAMP())", RefundRealmId(), auction, account, guid, itemGuid, mailId);
                trans->PAppend("UPDATE {} SET status=1,updated_at=UNIX_TIMESTAMP() WHERE auction_id={} "
                    "AND account_id={} AND character_guid={} AND bid_rp={} AND status=0",
                    Bids(), auction, account, guid, amount);
                CharacterDatabase.DirectCommitTransaction(trans);
                delivered = bool(CharacterDatabase.PQuery(
                    "SELECT 1 FROM appdata.blackmarket_award_log WHERE realm_id={} AND auction_id={} "
                    "AND mail_id={} AND item_guid={}", RefundRealmId(), auction, mailId, itemGuid));
                return delivered;
            });
    if (!delivered)
        return false;
    if (player)
        player->SendNewMail();
    std::string msg = Trinity::StringFormat("|cffABD473[암시장알림]|r [{}] {} RP 낙찰.", proto->Name1.c_str(), amount);
    sWorld->SendServerMessage(SERVER_MSG_STRING, msg.c_str(), 0);
    return true;
}

static bool SettleBlackMarketAuction(uint32 auction, uint32 entry, uint32 guid, uint64 amount)
{
    using namespace BlackMarketRP;
    if (guid || amount)
    {
        if (!guid || !amount)
            return false;

        // A missing or transferred winner must never turn into a loser refund.
        QueryResult winner = CharacterDatabase.PQuery(
            "SELECT b.account_id,b.status,EXISTS(SELECT 1 FROM characters c WHERE c.guid=b.character_guid "
            "AND c.account=b.account_id) FROM {} b WHERE b.auction_id={} AND b.character_guid={} "
            "AND b.bid_rp={} AND b.status IN (0,1) LIMIT 2",
            Bids(), auction, guid, amount);
        if (!winner || winner->GetRowCount() != 1)
            return false;
        uint32 account = winner->Fetch()[0].GetUInt32();
        if (!account)
            return false;
        // A deleted character cannot receive mail. Its recorded account is still
        // excluded from refunds, and all other bidders can be paid immediately.
        bool awarded = winner->Fetch()[1].GetUInt8() == 1
            ? bool(CharacterDatabase.PQuery("SELECT 1 FROM appdata.blackmarket_award_log "
                "WHERE realm_id={} AND auction_id={} AND account_id={} AND character_guid={}",
                RefundRealmId(), auction, account, guid))
            : winner->Fetch()[2].GetUInt32() && DeliverBlackMarketWinner(auction, entry, guid, account, amount);

        QueryResult losers = CharacterDatabase.PQuery(
            "SELECT account_id,character_guid,bid_rp FROM {} WHERE auction_id={} AND account_id<>{} "
            "AND status=0 AND bid_rp>0 AND token_item_guid=0", Bids(), auction, account);
        if (losers)
        {
            do
            {
                Field* f = losers->Fetch();
                Refund r{ auction, f[0].GetUInt32(), f[1].GetUInt32(), f[2].GetUInt32(), 0 };
                uint32 before = 0, after = 0;
                if (Credit(r, "DIRECT", before, after))
                    SendRefundNotice(r, before, after);
            } while (losers->NextRow());
        }
        if (!awarded)
            return false;
    }

    // Expired auctions cannot accept bids. Keep them retryable until every
    // positive bid is settled, including after process or database restarts.
    QueryResult pending = CharacterDatabase.PQuery(
        "SELECT COUNT(*) FROM {} WHERE auction_id={} AND bid_rp>0 AND status=0", Bids(), auction);
    if (!pending || pending->Fetch()[0].GetUInt64())
        return false;

    std::string finish = Trinity::StringFormat(
        "UPDATE blackmarket_auction SET auction_status='completed' WHERE auction_id={} "
        "AND auction_status='active' AND end_time<=UNIX_TIMESTAMP() "
        "AND IFNULL(bidder_guid,0)={} AND current_bid={}", auction, guid, amount);
    return WorldDatabase.DirectExecuteAndCheckAffectedRows(finish.c_str(), 1);
}

class BlackMarketAuctionScheduler : public WorldScript
{
public:
    BlackMarketAuctionScheduler() : WorldScript("BlackMarketAuctionScheduler") {}

    void OnUpdate(uint32 /*diff*/) override
    {
        static time_t nextCheck = 0;
        time_t now = GameTime::GetGameTime();
        if (!s_BlackMarketReady || now < nextCheck)
            return;
        nextCheck = now + 5;

        QueryResult rows = WorldDatabase.Query(
            "SELECT auction_id,item_id,current_bid,bidder_guid FROM blackmarket_auction "
            "WHERE auction_status='active' AND end_time<=UNIX_TIMESTAMP()");
        if (!rows)
            return;
        do
        {
            Field* f = rows->Fetch();
            uint32 auction = f[0].GetUInt32();
            if (!SettleBlackMarketAuction(auction, f[1].GetUInt32(), f[3].GetUInt32(), f[2].GetUInt64()))
            {
                if (_warnings.insert(auction).second)
                    TC_LOG_ERROR("custom", "[BM] Settlement incomplete, will retry: realm={} auction={}", BlackMarketRP::RefundRealmId(), auction);
            }
            else
                _warnings.erase(auction);
        } while (rows->NextRow());
    }

private:
    std::unordered_set<uint32> _warnings;
};

// ============================================================================
//                             Spawner
// ============================================================================
class BlackMarketSpawner : public WorldScript
{
public:
    BlackMarketSpawner() : WorldScript("BlackMarketSpawner") {}

    enum BMSpawnMode
    {
        BM_MODE_TEST     = 0,
        BM_MODE_MONTHLY  = 1,
        BM_MODE_INTERVAL = 2
    };

    static constexpr BMSpawnMode BM_MODE = BM_MODE_INTERVAL;
    static constexpr uint32 BM_TEST_DELAY_SEC = BM_TEST_START_DELAY_SEC;
    static constexpr uint32 BM_INTERVAL_MIN_DAYS = 3;
    static constexpr uint32 BM_INTERVAL_MAX_DAYS = 4;
    static constexpr uint32 BM_START_HOUR_MIN = 20;
    static constexpr uint32 BM_START_HOUR_MAX = 22;

    static bool IsRealm2()
    {
        return IsBlackMarketTestRealm();
    }

    static uint32 GenerateMonthlySpawnTime()
    {
        time_t now = GameTime::GetGameTime();
        tm lt = *localtime(&now);

        int year  = lt.tm_year + 1900;
        int month = lt.tm_mon + 1;

        int day  = urand(1, 28);
        int hour = urand(BM_START_HOUR_MIN, BM_START_HOUR_MAX);
        int min  = urand(0, 59);

        tm when {};
        when.tm_year = year - 1900;
        when.tm_mon  = month - 1;
        when.tm_mday = day;
        when.tm_hour = hour;
        when.tm_min  = min;
        when.tm_sec  = 0;

        time_t ts = mktime(&when);
        if (ts <= now)
        {
            month += 1;
            if (month > 12)
            {
                month = 1;
                year += 1;
            }

            day  = urand(1, 28);
            hour = urand(BM_START_HOUR_MIN, BM_START_HOUR_MAX);
            min  = urand(0, 59);

            when = {};
            when.tm_year = year - 1900;
            when.tm_mon  = month - 1;
            when.tm_mday = day;
            when.tm_hour = hour;
            when.tm_min  = min;
            when.tm_sec  = 0;
            ts = mktime(&when);
        }

        return static_cast<uint32>(ts);
    }

    static uint32 GenerateIntervalSpawnTime()
    {
        time_t now = GameTime::GetGameTime();
        tm lt = *localtime(&now);

        int addDays = urand(BM_INTERVAL_MIN_DAYS, BM_INTERVAL_MAX_DAYS);
        lt.tm_mday += addDays;
        lt.tm_hour  = urand(BM_START_HOUR_MIN, BM_START_HOUR_MAX);
        lt.tm_min   = urand(0, 59);
        lt.tm_sec   = 0;

        time_t ts = mktime(&lt);

        if (ts <= now)
        {
            lt.tm_mday += BM_INTERVAL_MIN_DAYS;
            ts = mktime(&lt);
        }

        return static_cast<uint32>(ts);
    }

    void ScheduleNextSpawn(time_t now)
    {
        uint32 nextTs = 0;

        if (BM_MODE == BM_MODE_TEST)
        {
            nextTs = static_cast<uint32>(now) + BM_TEST_DELAY_SEC;
            TC_LOG_INFO("custom", "[BM][TEST] QuickNext: {}초 후({}) 스폰 예정",
                        BM_TEST_DELAY_SEC, nextTs);
        }
        else if (BM_MODE == BM_MODE_MONTHLY)
        {
            nextTs = GenerateMonthlySpawnTime();
            TC_LOG_INFO("custom", "[BM] 다음 월간 시작 스케줄 생성: next_spawn_time={}", nextTs);
        }
        else if (BM_MODE == BM_MODE_INTERVAL)
        {
            nextTs = GenerateIntervalSpawnTime();
            TC_LOG_INFO("custom", "[BM] 다음 3~4일 랜덤 시작 스케줄 생성: next_spawn_time={}", nextTs);
        }
        else
        {
            nextTs = GenerateMonthlySpawnTime();
            TC_LOG_INFO("custom", "[BM] BM_MODE 알 수 없음, 월간 스케줄로 대체 생성: next_spawn_time={}", nextTs);
        }

        std::string upsert = Trinity::StringFormat(
            "REPLACE INTO blackmarket_schedule (id, next_spawn_time, status) VALUES (1, {}, 1)",
            nextTs
        );

        WorldDatabase.Execute(upsert.c_str());

        m_spawnTime   = time_t(nextTs);
        m_warningSent = false;
        m_spawned     = false;
    }

    void OnStartup() override
    {
        time_t now = GameTime::GetGameTime();

        SetBlackMarketActiveUntil(0);

        // Initialization is idempotent. Do not expose new auctions if the DB
        // cannot guarantee atomic RP updates or unique bids per account.
        s_BlackMarketReady = false;
        std::string bids = BlackMarketRP::Bids();
        if (BlackMarketRP::Ready())
        {
            QueryResult schema = WorldDatabase.PQuery(
                "SELECT COUNT(*) FROM information_schema.tables WHERE engine='InnoDB' AND "
                "((table_schema=DATABASE() AND table_name='blackmarket_auction') OR "
                "(table_schema='appdata' AND table_name IN ('account_data','{}')))", bids.substr(8));
            QueryResult uniqueKey = WorldDatabase.PQuery(
                "SELECT index_name FROM information_schema.statistics WHERE table_schema='appdata' "
                "AND table_name='{}' AND non_unique=0 GROUP BY index_name "
                "HAVING COUNT(*)=2 AND SUM(column_name IN ('auction_id','account_id'))=2 LIMIT 1", bids.substr(8));
            QueryResult mailTables = CharacterDatabase.Query(
                "SELECT COUNT(*) FROM information_schema.tables WHERE table_schema=DATABASE() "
                "AND table_name IN ('mail','mail_items','item_instance') AND engine='InnoDB'");
            s_BlackMarketReady = schema && schema->Fetch()[0].GetUInt64() == 3 && uniqueKey &&
                mailTables && mailTables->Fetch()[0].GetUInt64() == 3;
            if (s_BlackMarketReady)
                AuditBlackMarketBids();
        }
        if (!s_BlackMarketReady)
        {
            TC_LOG_ERROR("custom", "[BM] Disabled: check RealmID, InnoDB, appdata grants and unique (auction_id,account_id) key");
            return;
        }

        if (IsRealm2())
        {
            // Do not close outstanding test auctions without settling their bids.
            if (RestoreActiveBlackMarket(now))
            {
                m_spawnTime = 0;
                m_spawned = true;
                return;
            }

            m_spawnTime   = now + BM_TEST_DELAY_SEC;
            m_warningSent = true;
            m_spawned     = false;

            TC_LOG_INFO("custom", "[BM][REALM2] 서버 시작 {}초 후 암시장 시작 예정: next_spawn_time={}",
                        BM_TEST_DELAY_SEC, uint32(m_spawnTime));
            return;
        }

        bool activeMarketRestored = RestoreActiveBlackMarket(now);
        (void)activeMarketRestored;

        QueryResult r = WorldDatabase.Query("SELECT next_spawn_time, status FROM blackmarket_schedule WHERE id=1");
        if (!r)
        {
            ScheduleNextSpawn(now);
            return;
        }

        Field* f = r->Fetch();
        uint32 nextSpawn = f[0].GetUInt32();
        uint32 status    = f[1].GetUInt32();

        m_spawnTime   = time_t(nextSpawn);
        m_warningSent = false;
        m_spawned     = false;

        if (status == 0 || m_spawnTime <= now)
        {
            TC_LOG_INFO("custom", "[BM] 기존 스케줄이 비활성/과거(next_spawn_time={}, status={}), 새 스케줄 생성",
                        nextSpawn, status);
            ScheduleNextSpawn(now);
        }
    }

    void OnUpdate(uint32 /*diff*/) override
    {
        time_t now = GameTime::GetGameTime();

        if (s_BlackMarketActiveUntil != 0 && now >= s_BlackMarketActiveUntil)
        {
            SetBlackMarketActiveUntil(0);
            DespawnBlackMarketNpc();
        }

        if (m_restoreActiveMarket && IsBlackMarketActive() && now >= m_restoreRetryAt)
        {
            if (RestoreActiveBlackMarketNpc(s_BlackMarketActiveUntil))
                m_restoreActiveMarket = false;
            else
                m_restoreRetryAt = now + 60;
        }

        if (m_spawnTime == 0)
        {
            UpdateBlackMarketPortalPhase();
            return;
        }

        UpdateBlackMarketPortalPhase();

        if (!m_warningSent && now >= (m_spawnTime - 3600))
        {
            // (void)std::system("php /home/esotar/fcm/send_fcm_BM.php 'alert' '암거상 노사장이 1시간뒤 방문예정입니다.' > /dev/null 2>&1 &");
            if (!IsBlackMarketTestRealm())
            {
                SendFcmCategory(
                    9,
                    "blackmarket",
                    "[암시장] 암시장 예정",
                    "암거상이 1시간후에 방문 예정입니다.",
                    0
                );
            }

            m_warningSent = true;
        }

        if (!m_spawned && now >= m_spawnTime)
        {
            if (SpawnNPC())
            {
                m_spawned = true;

                if (IsRealm2())
                    m_spawnTime = 0;
                else
                    ScheduleNextSpawn(now);
            }
            else
            {
                m_spawnTime = now + 60;
                m_warningSent = true;
                TC_LOG_ERROR("custom", "[BM] 암시장 시작 실패. 60초 후 재시도합니다.");
            }
        }
    }

private:
    time_t m_spawnTime = 0;
    time_t m_restoreRetryAt = 0;
    bool   m_warningSent = false;
    bool   m_spawned = false;
    bool   m_restoreActiveMarket = false;

    bool RestoreActiveBlackMarket(time_t now)
    {
        QueryResult active = WorldDatabase.Query(
            "SELECT IFNULL(MAX(end_time),0) "
            "FROM blackmarket_auction "
            "WHERE auction_status='active' AND end_time > UNIX_TIMESTAMP()"
        );

        if (!active)
            return false;

        uint32 activeUntil = active->Fetch()[0].GetUInt32();
        if (activeUntil <= uint32(now))
            return false;

        SetBlackMarketActiveUntil(time_t(activeUntil));

        if (RestoreActiveBlackMarketNpc(time_t(activeUntil)))
            m_restoreActiveMarket = false;
        else
        {
            m_restoreActiveMarket = true;
            m_restoreRetryAt = now + 60;
            TC_LOG_ERROR("custom", "[BM] 운영 중 암시장 NPC 복구 실패. 60초 후 재시도합니다: active_until={}", activeUntil);
        }

        TC_LOG_INFO("custom", "[BM] 운영 중 암시장 복구: active_until={}, remaining_sec={}",
                    activeUntil, uint32(activeUntil - uint32(now)));

        return true;
    }

    bool RestoreActiveBlackMarketNpc(time_t activeUntil)
    {
        // 암거상은 필드에 고정 배치되어 있으므로 복구 시에도 소환하지 않는다.
        time_t now = GameTime::GetGameTime();
        uint32 remainingSec = activeUntil > now ? uint32(activeUntil - now) : 1;

        TC_LOG_INFO("custom", "[BM] 운영 중 암시장 복구 완료: 고정 스폰 NPC 사용, remaining_sec={}", remainingSec);
        return true;
    }

    void BroadcastSpawn(Creature* /*npc*/)
    {
        uint32 durationSec = GetBlackMarketDurationSec();
        char const* durationText = GetBlackMarketDurationText();

        SetBlackMarketActiveUntil(GameTime::GetGameTime() + durationSec);

        std::string worldMsg = Trinity::StringFormat(
            "|cffFF0000[암시장 알림]|r 암시장 상인이 왔습니다. {}동안 거래가 가능합니다.",
            durationText
        );

        sWorld->SendServerMessage(
            SERVER_MSG_STRING,
            worldMsg.c_str(),
            0
        );

        if (!IsBlackMarketTestRealm())
        {
            SendFcmCategory(
                3,
                "blackmarket",
                "[암시장] 암시장 시작",
                Trinity::StringFormat("암거상 방문 {}동안 영업합니다.", durationText),
                0
            );
        }
    }

    void BroadcastSpawnGold(Creature* /*npc*/)
    {
        // 암거상 관련 NPC는 필드에 고정 배치되어 있으므로 스크립트에서 삭제하지 않는다.
    }

    bool SpawnNPC()
    {
        // 암거상은 이미 필드에 고정 배치되어 있으므로 여기서는 NPC를 소환하지 않는다.
        // 스케줄 시간이 되면 경매 데이터만 생성하고 포털/공지는 활성화한다.
        // 앱 FCM 알림은 RealmID=2 테스트 서버에서는 발송하지 않는다.
        s_BlackMarketNpcGuid = ObjectGuid::Empty;
        s_BlackMarketNpcMapId = 0;

        uint32 groupId = static_cast<uint32>(GameTime::GetGameTime());

        uint32 created  = 0;
        uint32 attempts = 0;
        const uint32 kMaxAttempts = AUCTION_VISIBLE * 20;
        std::unordered_set<uint32> selectedItems;

        while (created < AUCTION_VISIBLE && attempts < kMaxAttempts)
        {
            ++attempts;

            uint32 catId = BM_CATEGORY_IDS[urand(0, BM_CATEGORY_IDS.size() - 1)];

            std::string qItem = Trinity::StringFormat(
                "SELECT s.game_item_id "
                "FROM appdata.shop_items s "
                "WHERE s.category_id = {} "
                "ORDER BY RAND() LIMIT 1",
                catId
            );

            QueryResult itemR = CharacterDatabase.Query(qItem.c_str());
            if (!itemR)
                continue;

            uint32 item = itemR->Fetch()[0].GetUInt32();
            if (selectedItems.count(item))
                continue;

            {
                std::string qWorldItem = Trinity::StringFormat(
                    "SELECT entry FROM item_template WHERE entry={} LIMIT 1",
                    item
                );

                if (!WorldDatabase.Query(qWorldItem.c_str()))
                    continue;
            }

            selectedItems.insert(item);
            time_t end = GameTime::GetGameTime() + GetBlackMarketDurationSec();

            uint64 minIncRP = MIN_INCREMENT_RP;

            std::string ins = Trinity::StringFormat(
                "INSERT INTO blackmarket_auction "
                "(item_id, start_price, current_bid, bidder_guid, end_time, auction_status, group_id, extend_count, min_increment, bid_count) "
                "VALUES ({}, {}, 0, 0, {}, 'active', {}, 0, {}, 0)",
                item,
                static_cast<uint64_t>(MIN_START_RP),
                static_cast<uint32_t>(end),
                groupId,
                static_cast<uint64_t>(minIncRP)
            );

            if (!WorldDatabase.CommitSingleRowUpdates({ ins }))
            {
                TC_LOG_ERROR("custom", "[BM] Failed to confirm auction insert for item {}", item);
                break;
            }
            ++created;
        }

        if (created < AUCTION_VISIBLE)
        {
            TC_LOG_WARN("custom", "[BM] 경매 아이템을 충분히 채우지 못했습니다: {}/{} (시도횟수 {})",
                        created, AUCTION_VISIBLE, attempts);
        }
        else
        {
            TC_LOG_INFO("custom", "[BM] 경매 아이템 {}개 정상 등록 (시도횟수 {})",
                        created, attempts);
        }

        if (!created)
            return false;

        BroadcastSpawn(nullptr);
        return true;
    }
};

//                            RP Refund Item
// ============================================================================
class item_blackmarket_rp_refund : public ItemScript
{
public:
    item_blackmarket_rp_refund() : ItemScript("item_blackmarket_rp_refund") { }

    bool OnUse(Player* player, Item* item, SpellCastTargets const&) override
    {
        using namespace BlackMarketRP;
        if (!player || !item)
            return true;

        // Consume the use request even on failure. Returning false would let
        // the normal item spell consume a token that was never credited.
        player->SendEquipError(EQUIP_ERR_OK);
        uint32 account = player->GetSession()->GetAccountId();
        uint64 token = item->GetGUID().GetCounter();
        Refund r{};
        if (item->GetEntry() != TokenEntry || item->GetCount() != 1 ||
            item->GetOwnerGUID() != player->GetGUID() || !FindToken(token, account, r))
        {
            player->GetSession()->SendNotification("이 계정에서 환급 가능한 토큰 기록을 확인할 수 없습니다.");
            TC_LOG_WARN("custom", "[BM] Token rejected: realm={} account={} token={}", RefundRealmId(), account, token);
            return true;
        }

        uint32 before = 0, after = 0;
        if (!Credit(r, "TOKEN", before, after))
        {
            player->GetSession()->SendNotification("환급을 확인하지 못해 토큰을 보존했습니다. 관리자에게 문의해주세요.");
            return true;
        }

        player->DestroyItem(item->GetBagSlot(), item->GetSlot(), true);
        player->GetSession()->SendNotification("[암시장] %u RP 환급 완료 (잔액 %u → %u RP)", r.amount, before, after);
        return true;
    }
};

// ============================================================================
//                            Register
// ============================================================================
void AddSC_custom_blackmarket()
{
    new npc_black_market_auctioneer();
    new BlackMarketAuctionScheduler();
    new BlackMarketSpawner();
    new item_blackmarket_rp_refund();
}
