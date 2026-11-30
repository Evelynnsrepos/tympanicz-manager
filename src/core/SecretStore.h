// SecretStore: small synchronous wrapper around the OS keychain (QtKeychain): libsecret/KWallet
// on Linux, Credential Manager on Windows, Keychain on macOS/iOS, Keystore on Android.
// Only secrets (tokens, passwords) go here; everything else stays in QSettings.
#pragma once

#include <QString>

namespace SecretStore {
// Each call blocks briefly in a local event loop. Empty result means "not stored".
QString read(const QString &key);
bool write(const QString &key, const QString &value);   // false if the keychain refused
void remove(const QString &key);
}
