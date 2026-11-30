// MediaKeys: hardware media keys and OS now-playing controls on Windows and macOS
// (Linux uses Mpris). Next/previous move between chapters, like the MPRIS adaptor.
#pragma once

class QObject;
class PlayerEngine;

// Call once after the player exists; host owns whatever the platform code allocates.
void registerMediaKeys(QObject *host, PlayerEngine *player);
