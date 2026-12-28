// AndroidMedia: carries MediaRemote (what plays, commands) and MediaTree (menus for the car) to and from the
// Java side in packaging/android/src, which owns the media session, notification and audio focus.
// Only built on Android (see CMakeLists.txt); the counterpart of Mpris and MediaKeys.
#pragma once

class MediaRemote;
class MediaTree;

// Call once, on the Qt thread, when everything behind the two is set up.
void registerAndroidMedia(MediaRemote *remote, MediaTree *tree);
