// AppContext, part 3: setting this device up from another one (SetupTransfer), and what has to happen when settings
// arrive from elsewhere while the app runs, over the sync server or that way.
#include "AppContext.h"

#include "abs/AbsClient.h"
#include "account/Profile.h"
#include "account/SyncClient.h"
#include "core/Device.h"
#include "library/MixPlaylists.h"
#include "sources/FetchClient.h"
#include "sources/NavidromeSource.h"
#include "sources/YouTubeSource.h"
#include "theme/ThemeEngine.h"
#include "transfer/LoginVault.h"
#include "transfer/SetupBundle.h"
#include "transfer/SetupTransfer.h"

#include <QSettings>

void AppContext::wireSetup()
{
    // A theme picked or edited on another device shows up here without a restart.
    connect(m_accountSync, &SyncClient::applied, this, &AppContext::settingsArrived);
    m_logins = new LoginVault(m_abs, m_navidrome, m_fetch, m_accountSync, this);
    connect(m_logins, &LoginVault::signedIn, this, [this] { setSetupDone(true); });
    auto *bundle = new SetupBundle(m_abs, m_navidrome, m_fetch, m_accountSync, this);
    connect(bundle, &SetupBundle::applied, this, [this](const QStringList &keys) {
        settingsArrived(keys);
        const QSettings s;
        if (keys.contains("set/profile/name"))
            m_profile->setName(s.value("profile/name").toString());
        if (keys.contains("set/youtube/instance"))
            m_youtube->setInstance(s.value("youtube/instance").toString());
    });
    m_transfer = new SetupTransfer({[bundle] { return bundle->have(); },
                                    [bundle](const QString &device, const QJsonArray &has, std::function<void(const QJsonObject &)> done) {
                                        bundle->collect(device, has, std::move(done));
                                    },
                                    [bundle](const QJsonObject &setup, const QString &from) { return bundle->apply(setup, from); }},
                                   Device::name(), this);
    connect(m_transfer, &SetupTransfer::received, this, [this] {
        setSetupDone(true);
        emit loginsWontLastChanged();
    });
}

void AppContext::settingsArrived(const QStringList &keys)
{
    for (const QString &k : keys)
        if (k == "set/theme/path" || (k.startsWith("theme/") && m_theme->path().endsWith(k.mid(6)))) {
            m_theme->load(QSettings().value("theme/path", m_theme->path()).toString());
            break;
        }
    for (const QString &k : keys)
        if (k.startsWith("mix/")) {
            m_mixes->reload();
            break;
        }
}
