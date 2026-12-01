# Changelog

This is the "scath" line of Conquer v5, a fork of the GPL release
prepared by Juan Manuel Méndez Rey (vejeta).  Release versions carry a
`+scath` suffix to tell them apart from other Conquer v5 releases.

The version shown to players is `RELEASE` in
`gpl-release/Include/patchlevel.h`.  The data file format is still
identified as "Version 5.0b", patch level 28, so campaigns created by
any of these releases (or by the original v5.0b) remain compatible.

## 5.1.1+scath (unreleased)

### Building
- Builds without warnings with GCC and Clang (`-Wall -Wextra -Wformat=2`
  and more) for every C standard from C99 to C23, on Linux (glibc and
  musl), macOS, FreeBSD, OpenBSD and NetBSD; `WERROR=1` makes warnings
  errors.
- Portable configuration: curses found with pkg-config, libcrypt only
  where needed, GNU make (`gmake`) on the BSDs.
- Hardened release builds by default (stack protector, PIE, fortify,
  full RELRO on ELF systems).  `EXTRA_CFLAGS`/`EXTRA_LDFLAGS` for
  distribution flags; `SANITIZE=1` for debug builds.
- K&R compatibility macros replaced by ANSI C; obsolete system
  declarations removed.

### Security (conquer and conqrun are installed set-user-id)
- Privileges are switched explicitly: player files are accessed as the
  player, and the player's editor runs with privileges permanently
  dropped.  The environment is cleaned when running privileged.
- No shell is used any more: file removal, the news sorter and gzip are
  run directly (nation names could previously inject shell commands).
- Players may only select campaigns by name; directory environment
  variables are only honoured for the game administrator.
- All string copies and formatting are bounded; many buffer overflows
  fixed (home directory paths, long login names, environment options,
  the transfer screen, the nations file, lock files, ...).
- Secure temporary files for editing; `conqrun -o` writes as the user.
- Nation names restricted to letters, digits, `_` and `-`.

### Fixes
- Data files are written with gzip and only replace the old file once
  completely written; old `Data.Z` files are still read.  A missing
  `compress` program used to destroy the campaign.
- Wrong `printf` formats (64-bit values, pointers), player text used as
  a format string, an inverted navy efficiency prompt, god's mail
  nickname, the transmute message, window resizing (no more TIOCSTI),
  and several smaller bugs.

### Documentation
- The documentation is now Markdown (`gpl-release/Docs/*.md`); the
  in-game help is generated from it by a small C program, so nroff and
  groff are no longer needed.

### Testing
- `gpl-release/tests/run-tests.sh` builds, creates a world and plays
  five turns with a fixed random seed, comparing the results with
  those of the original code; GitHub Actions runs it on Linux (glibc,
  musl, and with ASan/UBSan) and macOS, and CodeQL scans the code.
  (The BSDs are supported by the build but not currently tested.)

## 5.1+scath

The original import (git tag `v5.1+scath`): Conquer v5.0b patch level
28 as relicensed under the GPL, with the build system and packaging of
the vejeta/conquerv5 project.
