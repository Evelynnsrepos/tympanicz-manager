// FakeSecrets: SecretStore in memory, for tests, so they never touch the keychain of the computer they run on.
// Include it in one source file instead of linking SecretStore.cpp.
#pragma once

#include <QHash>

#include "core/SecretStore.h"

inline QHash<QString, QString> &fakeSecrets()
{
    static QHash<QString, QString> all;
    return all;
}
QString SecretStore::read(const QString &key) { return fakeSecrets().value(key); }
bool SecretStore::write(const QString &key, const QString &value)
{
    value.isEmpty() ? void(fakeSecrets().remove(key)) : void(fakeSecrets().insert(key, value));
    return true;
}
bool SecretStore::unsaved() { return false; }
void SecretStore::remove(const QString &key) { fakeSecrets().remove(key); }
