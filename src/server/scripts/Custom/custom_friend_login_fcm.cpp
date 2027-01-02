#include "CustomRP.h"
#include "DatabaseEnv.h"
#include "GameTime.h"
#include "Log.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "WorldSession.h"

#include <atomic>
#include <exception>
#include <string>
#include <chrono>
#include <future>
#include <utility>
#include <mutex>
#include <unordered_map>

namespace
{
    static constexpr uint32 FRIEND_FCM_CATEGORY_ID = 7;
    static constexpr uint32 FRIEND_LOGIN_FCM_COOLDOWN_MINUTES = 30;

    static constexpr uint32 MAIL_FCM_CATEGORY_ID = 6;
    static constexpr uint32 MAIL_FCM_INTERVAL_MS = 60 * 1000;
    static constexpr uint32 MAIL_FCM_LIMIT = 50;
    static constexpr uint8 MAIL_CHECK_MASK_READ_SQL = 1;

    // Player GUID counters are nonzero. Reserve zero for the single mail scan.
    constexpr uint32 MailJob = 0;
    uint32 g_MailCursor = 0;
    std::atomic_bool g_Stopping{ false };
    std::mutex g_JobsLock;
    std::unordered_map<uint32, std::future<void>> g_Jobs;

    template<class Work>
    void QueueFcmJob(uint32 key, Work work)
    {
        std::lock_guard<std::mutex> guard(g_JobsLock);
        if (g_Stopping)
            return;

        for (auto it = g_Jobs.begin(); it != g_Jobs.end();)
        {
            if (it->second.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
                it = g_Jobs.erase(it);
            else
                ++it;
        }

        if (!g_Jobs.try_emplace(key).second)
            return;

        try
        {
            g_Jobs.at(key) = std::async(std::launch::async, [work = std::move(work), key]()
            {
                try
                {
                    if (!g_Stopping)
                        work();
                }
                catch (...)
                {
                    TC_LOG_ERROR("custom", "FCM job {} failed", key);
                }
            });
        }
        catch (std::exception const& ex)
        {
            g_Jobs.erase(key);
            TC_LOG_ERROR("custom", "Cannot start FCM job {} ({})", key, ex.what());
        }
    }

    void StopFcmJobs()
    {
        decltype(g_Jobs) pending;
        {
            std::lock_guard<std::mutex> guard(g_JobsLock);
            g_Stopping = true;
            pending.swap(g_Jobs);
        }

        // Finish in-flight requests and their DB writes before StopDB closes the pools.
        for (auto& job : pending)
            job.second.wait();
    }

    std::string SqlEscape(std::string const& value)
    {
        std::string escaped;
        escaped.reserve(value.size() + 8);

        for (char ch : value)
        {
            switch (ch)
            {
                case '\0': escaped += "\\0"; break;
                case '\n': escaped += "\\n"; break;
                case '\r': escaped += "\\r"; break;
                case '\\': escaped += "\\\\"; break;
                case '\'': escaped += "\\'"; break;
                case '"':  escaped += "\\\""; break;
                case '\x1a': escaped += "\\Z"; break;
                default: escaped += ch; break;
            }
        }

        return escaped;
    }

    void NotifyFriendAccountsBackground(uint32 loginAccountId, uint32 loginCharacterGuid, std::string characterName)
    {
        QueryResult result = CharacterDatabase.PQuery(
            "SELECT DISTINCT owner.account "
            "FROM character_social s "
            "INNER JOIN characters owner ON owner.guid = s.guid "
            "INNER JOIN lightguardian_community.fcm_device_token d "
            "    ON d.account_id = owner.account AND d.is_active = 1 AND d.fcm_token <> '' "
            "INNER JOIN lightguardian_community.fcm_user_preference p "
            "    ON p.account_id = owner.account AND p.is_enabled = 1 AND p.category_code IN ('7', 'friend') "
            "LEFT JOIN lightguardian_community.fcm_friend_login_cooldown cd "
            "    ON cd.target_account_id = owner.account AND cd.login_character_guid = {} "
            "WHERE s.friend = {} "
            "  AND (s.flags = 0 OR (s.flags & 1) <> 0) "
            "  AND owner.account <> {} "
            "  AND (cd.last_sent_at IS NULL OR cd.last_sent_at < DATE_SUB(NOW(), INTERVAL {} MINUTE)) "
            "ORDER BY owner.account",
            loginCharacterGuid,
            loginCharacterGuid,
            loginAccountId,
            FRIEND_LOGIN_FCM_COOLDOWN_MINUTES
        );

        if (!result)
            return;

        do
        {
            if (g_Stopping)
                return;

            uint32 targetAccountId = result->Fetch()[0].GetUInt32();

            if (!SendAccountFcmAndWait(FRIEND_FCM_CATEGORY_ID, "친구 접속 알림",
                    Trinity::StringFormat("{} 님이 접속했습니다.", characterName), targetAccountId))
                continue;

            LoginDatabase.PExecute(
                "INSERT INTO lightguardian_community.fcm_friend_login_cooldown "
                "(target_account_id, login_character_guid, login_account_id, login_character_name, last_sent_at) "
                "VALUES ({}, {}, {}, '{}', NOW()) "
                "ON DUPLICATE KEY UPDATE login_account_id = VALUES(login_account_id), "
                "login_character_name = VALUES(login_character_name), last_sent_at = NOW()",
                targetAccountId,
                loginCharacterGuid,
                loginAccountId,
                SqlEscape(characterName)
            );
        } while (result->NextRow());
    }

    void QueueFriendAccountsNotify(Player* player)
    {
        if (!player || !player->GetSession())
            return;

        uint32 loginAccountId = player->GetSession()->GetAccountId();
        uint32 loginCharacterGuid = uint32(player->GetGUID().GetCounter());
        std::string characterName = player->GetName();

        QueueFcmJob(loginCharacterGuid, [loginAccountId, loginCharacterGuid, characterName]()
        {
            NotifyFriendAccountsBackground(loginAccountId, loginCharacterGuid, characterName);
        });
    }

    void RunArrivedMailFcmBackground()
    {
        uint64 now = uint64(GameTime::GetGameTime());

        QueryResult result = CharacterDatabase.PQuery(
            "SELECT m.id, m.receiver, c.account, c.name, IFNULL(m.subject, '') "
            "FROM mail m "
            "INNER JOIN characters c ON c.guid = m.receiver "
            "LEFT JOIN lightguardian_community.fcm_mail_notify_log l ON l.mail_id = m.id "
            "WHERE m.deliver_time <= {} "
            "  AND m.expire_time > {} "
            "  AND (m.checked & {}) = 0 "
            "  AND l.mail_id IS NULL "
            "  AND m.id > {} "
            "  AND EXISTS (SELECT 1 FROM lightguardian_community.fcm_device_token d "
            "    INNER JOIN lightguardian_community.fcm_notification_category cat ON cat.id = 6 AND cat.is_active = 1 "
            "    LEFT JOIN lightguardian_community.fcm_user_preference pref "
            "      ON pref.account_id = d.account_id AND pref.category_code = cat.code "
            "    WHERE d.account_id = c.account AND d.is_active = 1 AND d.fcm_token <> '' "
            "      AND COALESCE(pref.is_enabled, 1) = 1) "
            "ORDER BY m.id ASC "
            "LIMIT {}",
            now,
            now,
            uint32(MAIL_CHECK_MASK_READ_SQL),
            g_MailCursor,
            MAIL_FCM_LIMIT
        );

        uint32 processed = 0;
        if (result)
        {
            do
            {
                if (g_Stopping)
                    return;

                Field* fields = result->Fetch();

                uint32 mailId = fields[0].GetUInt32();
                uint32 receiverGuid = fields[1].GetUInt32();
                uint32 receiverAccountId = fields[2].GetUInt32();
                std::string subject = fields[4].GetString();

                ++processed;
                g_MailCursor = mailId;
                if (!SendAccountFcmAndWait(MAIL_FCM_CATEGORY_ID, "[우편] 새 우편 도착",
                        subject.empty() ? "새 우편이 도착했습니다."
                            : Trinity::StringFormat("새 우편이 도착했습니다. 제목: {}", subject),
                        receiverAccountId))
                    continue;

                CharacterDatabase.PExecute(
                    "INSERT IGNORE INTO lightguardian_community.fcm_mail_notify_log "
                    "(mail_id, receiver_guid, receiver_account_id, sent_at) "
                    "VALUES ({}, {}, {}, NOW())",
                    mailId,
                    receiverGuid,
                    receiverAccountId
                );
            } while (result->NextRow());
        }

        if (processed < MAIL_FCM_LIMIT)
            g_MailCursor = 0;
    }
}

class custom_friend_login_fcm_player_script : public PlayerScript
{
public:
    custom_friend_login_fcm_player_script() : PlayerScript("custom_friend_login_fcm_player_script") { }

    void OnLogin(Player* player, bool /*firstLogin*/) override
    {
        QueueFriendAccountsNotify(player);
    }
};

class custom_mail_arrival_fcm_worldscript : public WorldScript
{
public:
    custom_mail_arrival_fcm_worldscript() : WorldScript("custom_mail_arrival_fcm_worldscript") { }

    void OnShutdown() override
    {
        StopFcmJobs();
    }

    void OnUpdate(uint32 diff) override
    {
        if (_timer > diff)
        {
            _timer -= diff;
            return;
        }

        _timer = MAIL_FCM_INTERVAL_MS;
        QueueFcmJob(MailJob, RunArrivedMailFcmBackground);
    }

private:
    uint32 _timer = MAIL_FCM_INTERVAL_MS;
};

void AddSC_custom_friend_login_fcm()
{
    new custom_friend_login_fcm_player_script();
    new custom_mail_arrival_fcm_worldscript();
}