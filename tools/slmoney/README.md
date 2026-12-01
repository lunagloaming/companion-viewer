# Global Accountant

(`slmoney` is its file name: the folder, the program and the Linux menu entry.)

A small Electron app that shows every viewer account's L$ balance, read from the
money logs Companion Viewer writes (`<user data folder>/<account>/money_log.txt`,
see `indra/newview/fsmoneylog.cpp`). It only reads; it never writes to the
viewer's folders. It is a separate program that comes with the viewer (on macOS
as an optional app of its own): Help > Global Accountant starts it.

- **Avatars tab:** one row per account folder, largest balance first. A folder
  without a money log shows `L$-` and sorts below `L$0`. Second Life accounts
  show their display name and profile picture.
- **An avatar's tab** (double-click or Enter on a row): income and expenses, one
  row per sending or receiving avatar with the count, total and latest date.
  Click a row (or Enter) to list its transactions, newest first. Times are local.
- **Live:** the window follows changes to the logs and new or removed account folders.
- **From the viewer:** Help > Global Accountant starts it (or brings the open window
  forward).

## Where it looks

| | user data (accounts, logs) | cache (name caches) |
|---|---|---|
| Linux | `~/.companionviewer`, `~/.firestorm`, `~/.firestorm_x64` | `<user data>/cache` |
| macOS | `~/Library/Application Support/CompanionViewer` (and `Firestorm`, `Firestorm_x64`) | `~/Library/Caches/<same>` |
| Windows | `%APPDATA%\CompanionViewer` (and `Firestorm`, `Firestorm_x64`) | `%LOCALAPPDATA%\<same>` |

An account found in more than one of these is one avatar, its logs merged.
Account folders are the ones named like `first_last` or `first_last.grid`.

## Profile pictures

The viewer's name cache (`avatar_name_cache.xml`) gives a Second Life account's
avatar key and display name. The picture comes from Second Life's public resident
page (`world.secondlife.com/resident/<key>`, checked at most once a week, kept in
the app's `pictures.json`) and `picture-service.secondlife.com`. The service
stretches the square pictures to 256 × 192, so they are shown squeezed back to
square. Other grids' accounts get a letter instead.

## Building

Needs Node.js with npm. `npm ci` once, then:

```
npm test              unit tests (src/ledger.test.js)
npm start             run from the source
./install-linux       build and install for this user: ~/Applications/slmoney and a menu entry
npm run dist:mac      a .dmg with slmoney.app in dist/ (on a Mac; ad-hoc signed; see below)
npm run dist:win      dist/Global Accountant Setup <version>.exe (on Windows, or Linux with Wine)
```

### Coming with the viewer

`npm run bundle:linux`, `bundle:mac` or `bundle:win` builds just the program into
`dist/` (`linux-unpacked`, `mac-universal/slmoney.app`, `win-unpacked`).

- **Linux and Windows:** when it is there, the viewer's packaging (`fs_bundle_slmoney` in
  `indra/newview/fs_viewer_manifest.py`) copies it to `slmoney/` beside the viewer. On Windows
  the viewer's installer also adds it to the viewer's Start menu folder.
- **macOS:** the viewer's disk image holds it as a second app, `Global Accountant.app`, beside
  the viewer's. It is optional: drag both apps to the same folder to have both. macOS shows an
  app under its folder's name, so `slmoney.app` has to be renamed to `Global Accountant.app`,
  as the Companion build does; the program inside is still `slmoney`. The same goes for the
  `slmoney.app` in the `dist:mac` disk image, or the viewer doesn't find it.

The viewer looks there first, then for a separate install (on macOS in `~/Applications` and
`/Applications`), once when it starts. Without it, the viewer works as usual and Help > Global
Accountant is hidden; after installing it, restart the viewer.

The macOS app isn't signed with an Apple Developer ID: the first time, open it from
**System Settings → Privacy & Security → Open Anyway**. The Windows installer isn't
code-signed either; SmartScreen asks for **More info → Run anyway**. It installs for
the current user with Start menu and desktop shortcuts.

`build/icon.png` is the Companion Viewer icon with a banknote; `build/make-icon.py`
remakes it from `doc/companionviewer_icon.png`.
