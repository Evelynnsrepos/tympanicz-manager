// MediaKeys: hardware media keys and OS now-playing controls on Windows and macOS
// (Linux uses Mpris). Keys act on the focused channel; next/previous move between chapters,
// like the MPRIS adaptor.
#pragma once

class QObject;
class ChannelMixer;

// Call once after the mixer exists; host owns whatever the platform code allocates.
void registerMediaKeys(QObject *host, ChannelMixer *mixer);
