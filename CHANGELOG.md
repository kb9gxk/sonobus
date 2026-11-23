# Changelog

What changed, newest first: the changes made in this fork (upstream's history is its own). Started 2026-11-22 from the git history; each change is added here from now on.

## [Unreleased]

- README: add fork notice with upstream credit and list of changes.
- Fix README binary-download pointer (this fork has no releases).
- Ignore local planning material.
- Headless: --input-channels=N, --input-groups=n,n,... and --send-channels=match|mono|stereo.
- Fix macOS packaging: set CMAKE_BUILD_TYPE at configure time.
- Speed up macOS CI: build arm64 only, not universal.
- Fix Android artifact upload: recursive glob for the APK path.
- Fix Android build: generate placeholder ic_notify drawable too.
- Fix Android build: generate a throwaway signing keystore.
- Fix Android build: use JDK 17 for sdkmanager, JDK 11 for the build.
- Fix Android build: use JDK 11, not 17.
- Fix Android build: generate placeholder mipmap launcher icons.
- Fix Android build: install the NDK/cmake versions AGP actually needs.
- Fix first-run GitHub Actions failures across all three platforms.
- Add GitHub Actions workflow for Windows/macOS/Android builds.
- Retry original username before falling back to auto-increment.
- Commit live peer state to cache before saving, not just on disconnect.
- Fix Windows CI: read file-variable content, not its path.
- Make ASIO support optional; disable it for Windows CI builds.
- Fix Windows CI: correct CMAKE_GENERATOR_INSTANCE syntax.
- Fix Windows CI: pin VS instance version explicitly too.
- Fix Windows CI: pin CMAKE_GENERATOR_INSTANCE explicitly.
- Add GitLab CI for Windows builds on GL-Runner2.
- Add Remember Local Track Solo / Remember Peer Solo toggles to Options.
- Cache, persist, and gate whole-peer/local solo state on load.
- Add PeerStateCache soloed field and Remember-Solo settings.
- Persist soloed state in ChannelGroupParams, matching muted.
