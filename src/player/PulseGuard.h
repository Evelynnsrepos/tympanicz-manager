// PulseGuard: keeps the app and its sound alive when Qt loses its connection to the sound server (Linux desktops).
// Qt then asks libpulse for the state of a connection that is gone, and libpulse ends the whole app for that.
#pragma once

#include <functional>

class QObject;

namespace PulseGuard {
// Makes Qt open its connection on this thread, the app's main one. Else it belongs to the thread of the first file
// that plays, and is never opened again once that file is closed.
void connectHere();
// `reopen` runs in `owner`'s thread some seconds after the connection was lost, when Qt has made a new one, and
// again as long as there is none.
void onLost(QObject *owner, std::function<void()> reopen);
}
