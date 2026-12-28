# Nix package for Tympanicz, used by flake.nix. Also works with plain callPackage.
{ lib, stdenv, cmake, ninja, pkg-config, kdePackages, libarchive, zlib }:

stdenv.mkDerivation {
  pname = "tympanicz";
  version = builtins.head (builtins.match ".*project\\(tympanicz VERSION ([0-9.]+).*" (builtins.readFile ../../CMakeLists.txt));

  src = lib.fileset.toSource {
    root = ../..;
    fileset = lib.fileset.unions [
      ../../CMakeLists.txt
      ../../cmake
      ../../fonts
      ../../packaging
      ../../qml
      ../../src
      ../../themes
    ];
  };

  nativeBuildInputs = [ cmake ninja pkg-config kdePackages.wrapQtAppsHook ];
  buildInputs = [ libarchive zlib ] ++ (with kdePackages; [
    qtbase
    qtdeclarative
    qtmultimedia
    qtspeech
    qtsvg
    qtimageformats
    qtwayland
    qtkeychain
  ]);
  cmakeFlags = [ (lib.cmakeBool "TYMPANICZ_SYSTEM_KEYCHAIN" true) ];

  meta = {
    description = "Audiobookshelf client for audiobooks, podcasts, ebooks and music";
    homepage = "https://github.com/Evelynnsrepos/tympanicz-manager";
    mainProgram = "tympanicz";
    platforms = lib.platforms.linux;
  };
}
