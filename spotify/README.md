# Spotify shelf for the RG Rotate

This development branch adds an optional Spotify shelf to plorpOS. Enable it
in Settings > Network Services. It runs independently of Muse and leaves the
local music library alone. The switch controls visibility only.

## Controls

- Press X to switch between the library and Now Playing. In Now Playing,
  tap the down arrow or swipe down on the art to collapse the player.
- Tap the mini-player or its right chevron to expand. Its pause button and
  Start toggle playback.
- Swipe left or right across Your Library, use the D-pad or either pair
  of shoulder buttons to switch tabs. Scroll with a vertical drag or hold
  up/down. A opens a collection or plays a selection.
- Y sorts playlist tracks by title, artist, album, newest addition,
  duration and original order. Sorting loads all remaining track metadata.
  It changes only the local view. Play all uses Spotify's playlist context.
- B backs out of a collection and exits from Now Playing. Select opens
  Setup from Now Playing.

## Build and test

From this directory on Linux or WSL, run `make test`. This needs a C
compiler, SDL2, SDL2_image, SDL2_ttf, libcrypto.so.3, Python 3 and Pillow.
Tests use synthetic data and do not require a Spotify account.
Run `./now --mock` for a desktop preview. Tab acts as Select.

For the Rotate, prepare the plorpOS Docker toolchain and sysroot-rotate
at repository root as in [the build guide](../docs/building.md). Run
`make arm rotate-ui` here. Build the Rotate launcher separately from
this branch. Include the SPOTIFY.png cards when deploying its assets.

## Developer installation

This branch does not bundle Soloist or credentials. Supply your own
compatible ARM64 Soloist executable and account. The tested runtime
was Soloist 2.0.0.27. The player uses the local control socket on port 8765.
The device also needs Python 3, curl, Bash, flock, timeout, SDL2 with
image and TTF support, OpenSSL 3 and the plorpOS Lato font.

Create /root/rg-spotify with mode 0700 on the device. Copy Spotify.sh,
control.sh, library.py, brand.png, now-arm64 and soloist into it. Install
monitor-arm64 there as monitor. Mark the three binaries executable.
For a fresh installation, create /mnt/SDCARD/.spotify-cache on the mounted
media partition and link /root/rg-spotify/cache-store to that directory.
Without the link the application uses local storage.

For setup, enable SSH and verify the Rotate's host key in the Linux or WSL
SSH client. Install sshpass on the computer. Run `bash start-setup.sh`
from this directory or use Spotify Setup.cmd with WSL. Supply your own
playback key and a personal Spotify Web API client ID. Register
`http://127.0.0.1:8888/callback` as the redirect. The helper forwards this
loopback callback over SSH and uses PKCE. Pair once from Spotify Devices
if requested. Later opens reuse the session.

## Storage and privacy

Keep data/ and library-auth.json in the private system directory. Root
access can expose account credentials. The media partition is readable
by anyone with the card. It contains Soloist's playback cache and a separate
temporary cache for metadata and artwork. The latter has a 64 MiB cap,
revalidates lists after five minutes on open and expires lists after a day
and images after seven days. Exit the app before changing accounts.
Run `python3 library.py logout` in the device app directory to remove
Web API access locally and clear the library cache. This leaves Soloist's
separate pairing intact.

The Spotify wordmark is from the [Spotify design guidelines](https://developer.spotify.com/documentation/design).
Spotify branding belongs to Spotify. This is an independent developer build.
