# Installing Tympanicz

Every push to `main` publishes new packages, so your package manager's normal update keeps you current.
The apt, dnf, pacman and Flatpak repos live on this project's GitHub Pages. They are served over https
but not GPG-signed, which is why the commands below tell the package manager to trust them.
The packages are for 64-bit Intel/AMD; the Nix flake also builds on ARM.

| System | Use |
|---|---|
| Debian 13, Ubuntu 26.04 and distros based on them | [apt](#apt) |
| Fedora 44 and 45 | [dnf](#dnf) |
| Arch, EndeavourOS, CachyOS | [pacman](#pacman) |
| NixOS, or Nix anywhere | [Nix](#nix) |
| Any other Linux, including Ubuntu 24.04 and Mint 22 (their Qt is too old for the apt package) | [Flatpak](#flatpak) |
| macOS (Apple silicon) | [Homebrew](#homebrew) |
| Windows | [Scoop](#scoop) |

## apt

```sh
echo "deb [arch=amd64 trusted=yes] https://evelynnsrepos.github.io/tympanicz-manager/apt $(. /etc/os-release; echo "${UBUNTU_CODENAME:-$VERSION_CODENAME}") main" \
  | sudo tee /etc/apt/sources.list.d/tympanicz.list
sudo apt update
sudo apt install tympanicz
```

## dnf

```sh
sudo curl -fo /etc/yum.repos.d/tympanicz.repo https://evelynnsrepos.github.io/tympanicz-manager/rpm/tympanicz.repo
sudo dnf install tympanicz
```

## pacman

Add this to the end of `/etc/pacman.conf`:

```ini
[tympanicz]
SigLevel = Optional TrustAll
Server = https://evelynnsrepos.github.io/tympanicz-manager/arch
```

```sh
sudo pacman -Syu tympanicz
```

## Nix

Try it without installing:

```sh
nix run github:Evelynnsrepos/tympanicz-manager
```

On NixOS with a flake, add the input and the package:

```nix
inputs.tympanicz.url = "github:Evelynnsrepos/tympanicz-manager";

# in a module that gets `inputs`:
environment.systemPackages = [ inputs.tympanicz.packages.${pkgs.stdenv.hostPlatform.system}.default ];
```

`nix flake update tympanicz` and a rebuild bring the newest version. Nix compiles it on your computer
(a few minutes).

## Flatpak

```sh
flatpak remote-add --user --if-not-exists --no-gpg-verify tympanicz \
  https://evelynnsrepos.github.io/tympanicz-manager/tympanicz.flatpakrepo
flatpak install --user tympanicz io.github.evelynnsrepos.tympanicz
```

Read4U and Piper run outside the Flatpak. To let Tympanicz start them, allow it once, then restart the app.
This lets the app run any program on your computer, so it is off unless you turn it on:

```sh
flatpak override --user --talk-name=org.freedesktop.Flatpak io.github.evelynnsrepos.tympanicz
```

The other packages don't need this. They also keep their settings in a different place than the Flatpak,
so you sign in once more after switching.

## Homebrew

```sh
brew tap evelynnsrepos/tympanicz https://github.com/Evelynnsrepos/tympanicz-manager
brew install --cask tympanicz
```

The app isn't notarized by Apple yet. If macOS refuses to open it, choose Open Anyway in
System Settings > Privacy & Security.

## Scoop

```powershell
scoop bucket add tympanicz https://github.com/Evelynnsrepos/tympanicz-manager
scoop install tympanicz
```

Homebrew and Scoop install the latest [release](https://github.com/Evelynnsrepos/tympanicz-manager/releases),
not every push.
