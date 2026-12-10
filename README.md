<img align="left" width="100" height="100" src="doc/companionviewer_icon.png" alt="Companion Viewer logo"/>

**Companion Viewer is a free client for 3D virtual worlds such as Second Life and various OpenSim worlds where users can create, connect and chat with others from around the world.**

It is based on [Firestorm](https://www.firestormviewer.org), so everything Firestorm does, it does too. This page lists what is different. Companion Viewer is not affiliated with or supported by the Firestorm project: please don't take Companion Viewer questions to Firestorm's support groups.

## Download

Builds are on the [Releases](https://github.com/lunagloaming/companion-viewer/releases) page: `.deb`, `.rpm` and Arch packages for Linux, a disk image for macOS 11 or later (Intel and Apple silicon), and an installer for 64-bit Windows.

Release builds are based on Firestorm's latest release. Nightly builds, marked Pre-release when one is published, follow Firestorm's development branch, so they also contain Firestorm's own unreleased changes. They are untested: expect bugs. A nightly installs beside a release build under its own name, Companion Viewer Nightly.

## How it differs from Firestorm

### Its own name, look and settings

- One build for Second Life and OpenSim: like Firestorm's OpenSim edition, it logs in to Second Life and to OpenSim grids, and it leaves out the licensed Havok physics library that Firestorm's Second Life edition includes.
- Its own name and artwork, and an ocean-blue theme in place of Firestorm's orange (in the default Grey theme of the Firestorm skin).
- It keeps its settings, chat logs and caches apart from Firestorm's: `~/.companionviewer` on Linux, `~/Library/Application Support/CompanionViewer` on macOS, `%APPDATA%\CompanionViewer` on Windows. A Firestorm install is never touched, and nothing is copied over from it automatically.
- Firestorm's online services are switched off: the message of the day, the Avatar Welcome Pack on first login, help and wiki links (including F1), Report Problem, and links to Firestorm's support and bug tracker. Where a grid's login page is hosted by Firestorm, a login page built into the viewer is shown instead.

### Different defaults

These are the starting settings of a new install. All of them can be changed in Preferences.

- **Moving and teleporting:** letter keys walk your avatar instead of starting a chat (press Enter to chat), and double-clicking on land teleports you there.
- **Sound:** master, interface, media and music sound on; sound effects, ambient sound and voice muted; no typing sound; voice chat off.
- **Chat and radar:** nearby chat is logged and uses the v2 style, with names on their own header line. The radar reports in nearby chat only when someone comes within chat range, with a sound. The radar shows the Greeted, Name, Tipped, Flags, Notes, Age, Height, Seen and Range columns. Friends logging in are announced in the console and nearby chat; logging out isn't announced. Chat messages are in Iosevka Moolin (see below).
- **Fewer pop-ups:** 73 alerts start switched off. These are hints, notices about something that has already happened, teleport and web page prompts, copy-to-clipboard notices, and confirmations for things that are easy to undo (closing IMs, quitting, deleting to the trash, hiding the interface). Alerts that guard against something hard to undo stay on. Turn any of them back on in Preferences > Notifications > Alerts.
- **No invalid-keystroke tip or beep** when a text box refuses a character, or when you arrow past the end of a list.
- **Toolbar** buttons sit on the right edge only. Help buttons are hidden.
- **Help menu:** Global Accountant, Set UI Size to Default, Set Window Size... and About, the same on the login screen and once logged in. Firestorm's other Help items are under Advanced > Help (Ctrl+Alt+D shows the Advanced menu); on the login screen they are under Debug > Help, and a grid's own help and about pages under Debug > OpenSim.
- **Windows:** People and Conversations open docked to the left edge at the first login, People taking the top third.
- **Inventory:** received items appear as an ordinary folder instead of a separate section below the inventory, and double-clicking clothing or attachments adds them to what you are wearing instead of replacing it.
- **Add, not Wear:** wherever a menu offers both Add and Wear for clothing or attachments, only Add is shown (inventory, outfit editor, an object's Put On menu, the object inspector, and the object pie menu's Wear is Add). Folders offer Add To Outfit without Replace Outfit; outfit folders keep Replace Outfit. Things dropped onto your avatar are added; hold Ctrl to put them on in place. Debug Settings > `FSShowWearWhereAddExists` brings Wear back.
- **Landmarks:** "Landmark this place" saves to the Favorites bar instead of the Landmarks folder.
- **Login screen:** the grid list is hidden. Turn on "Allow login to other grids" in Preferences > Advanced to show it.
- **Other:** RLVa is on; the default Bento idle animation plays; search includes all maturity levels; the L$ tracker records payments even while its window is closed; caches are 20 GB.

### Extra features

- **Greeted column in the radar.** Tick the people you have greeted. The ticks last even if someone leaves and comes back, and are kept for three hours after the viewer closes, so logging back in during a DJ set picks up where you left off (`FSRadarGreetingMemoryHours`). Back in the same region within that time, everyone who was there keeps their Seen time, and anyone who came while you were away counts as a new arrival. People who come within chat range after you arrive are shown in cyan at the top of the list until they are ticked, above tippers waiting for thanks ("Highlight people who arrive after me" in the radar's options menu turns that off). Welcoming people in nearby chat ticks the people you name, even when their display names use fancy lookalike letters. When a name fits more than one person nearby, it ticks those of them not greeted yet. What counts as a welcome is up to you: the Greetings window (radar options menu > Greetings...) holds regular expressions for it, "welcome" to start with, and for what never is ("you're welcome"), with a line to try them on (see [Greeting and tip patterns](#greeting-and-tip-patterns)). The automatic ticking can be turned off in the radar's options menu. A record of each session is kept in `greetings_log.txt` in your account's folder.
- **Tippers in the radar.** When a tip jar announces a tip in chat or an IM, the tipper gets a coin in the radar's Tipped column, right after the name, is unticked, and shown in green near the top of the list, below new arrivals waiting for a greeting, until you thank them by name in nearby chat, or tick Greeted for them yourself (for thanks the patterns don't catch, such as a nickname); then they are ticked again. The tip and thanks patterns are regular expressions in the Greetings window too (see [Greeting and tip patterns](#greeting-and-tip-patterns)). Right-click someone and choose Mark as tipper to set or clear it by hand; "Track those who have tipped" in the radar's options menu turns it all off.
- **Friends logging in and out.** Preferences > Notifications > People chooses Log In and Log Out notices separately, shown as toasts or in the console (which also puts them in nearby chat). With V2 chat headers, a notice is just a header: the name, "is online" and the time, with nothing below it.
- **Height column in the radar.** Each avatar's height as Edit Shape would show it, in its units, once their appearance has loaded.
- **Chat in a font of its own.** Chat messages, and what you type in the nearby chat, IM and group chat boxes, are shown in Iosevka Moolin, a build of [Iosevka](https://typeof.net/Iosevka/) that comes with the viewer, while the rest of the interface keeps its fonts. With V2 chat headers the header stays in the interface font; with V1 headers the whole line uses the chat font. Preferences > User Interface > Font > Chat message font picks another.
- **New version notice.** When a newer Companion Viewer is published, a window at startup says so, with its release notes and a button to its download page; nightly builds are told about newer nightlies. "Don't show this notice again" turns it off, and also stops the check itself; Preferences > Notifications > Alerts turns it back on. See [Privacy](#privacy).
- **Money log.** Every change to your L$ balance is written to `money_log.txt` in your account's folder: the time, the change, the balance after it, who it came from or went to, and what for.
- **Global Accountant** (Help menu) opens the Global Accountant app, which comes with the viewer and reads the money logs of every account you have logged in with on this computer. It lists each account's balance, largest first, with its Second Life profile picture and display name. Double-click an account to see its income and expenses, one row per avatar who paid it or was paid, with the number of payments, the total and the latest date; click a row to see each payment. It updates as the logs change, and only reads them. It keeps running after the viewer quits, and choosing Help > Global Accountant again brings its window back. On Windows it also has its own entry in the viewer's Start menu folder. On macOS it is a separate, optional app on the same disk image: drag both apps to the same folder. Without Global Accountant the menu item is hidden; after adding it, restart Companion Viewer.
- **Area Search** zooms the camera to an object when you double-click it in the list, instead of putting a marker on the map (Debug Settings > `FSAreaSearchDoubleClickZoom` brings the marker back), and doesn't zoom in from behind the wall a display hangs on. The list is sorted by distance, then by name. Closing it keeps your search for the session: reopened, it runs the search again.
- **Zoom from nearby chat.** Double-click a name in nearby chat to point the camera at that avatar, as double-clicking in the radar does. Someone outside your draw distance gets a short notice instead. `FSChatNameDoubleClickZoom` turns it off.
- **A placeholder for textures that never load.** A texture that fails to download is tried once more after 15 seconds. If that fails too, or no image has arrived after 4 minutes, the texture shows a placeholder image instead of staying blurry or grey for good. Texture Refresh (or a rebake, for avatars) fetches the real texture again. A PBR material that fails to load is drawn plain matte grey. Debug Settings > `FSMissingTexturePlaceholder` and `FSMissingMaterialPlaceholder` turn these off, and `FSMissingTextureTimeout` sets the wait.
- **Dockable windows.** Windows dock to the edges of the viewer window, as panels do in code editors, so they don't cover up your view of the world or your HUD attachments: a docked window takes its space from the view instead of floating over it. Right-click a window's title bar and choose an edge, or drag the window by its title bar until the mouse pointer reaches an edge of the viewer window. Several windows can share an edge: drop one onto a docked window to put it beside that one, and drag the edge between them to share the space differently. The first edge you dock to runs the full length of the window; an edge whose windows are all closed gives up its place to the ones still showing. Drag a docked window by its title bar to free it again. If a docked area ever takes space without showing its windows, they are placed again or freed after a few seconds. Windows too big for an edge, and a few that don't suit one (such as Preferences), stay floating; Debug Settings > `FSWindowEdgeDockExcluded` lists them, and `FSWindowEdgeDockByDragging` turns off docking by dragging.

### Greeting and tip patterns

What counts as a welcome, a tip or a thanks is set in the **Greetings window**: open the radar (People > Nearby), click its options menu (the gear button), and choose **Greetings...**. It has three tabs, Welcome, Tips and Thanks. Each holds a list of regular expressions, one per line, with a box underneath where you can type a line and see what would come of it. Case is ignored. The lists are kept per account, so each of your avatars can have its own.

A few signs cover almost everything in the lists:

| Pattern | Means |
| --- | --- |
| `\b` | the edge of a word, so `\bty\b` matches "ty" but not "type" |
| `(a\|b)` | a or b |
| `x?` | x or nothing: `,?` is an optional comma, `['’]?` an optional apostrophe |
| ` +` | one or more spaces |
| `^` and `$` | the start and the end of the line |
| `\d+` | a number |
| `L\$` | L$ (the `$` needs a backslash) |
| `(.+?)` | some text, as little as will do: in the Tips list, the tipper's name |

**Welcome and Thanks: every line counts.** A line you say in nearby chat is a welcome, or a thanks, when any line of the list matches it, and their order doesn't matter. The names in the rest of what you said are the people you meant. The Welcome tab has a second list for what is never a welcome; anything it matches is set aside first, so "you're welcome, Tamsin" doesn't tick Tamsin. To start with:

- Welcome: `\bwelcome\b`
- Never a welcome: `\byou['’]?re welcome\b`, `\byou are welcome\b`, `\b(your|ur|yer) welcome\b` and the same with very, so, most or more than before "welcome"
- Thanks: `\bthanks\b`, `\bthank +you\b`, `\bthx\b`, `\bty\b`, `\btysm\b` and a few more, one word each

To count "hi" as a welcome too, add a line `\bhi\b`.

**Tips are more complicated,** for two reasons:

1. **The line has to pick out the name.** A tip jar's message names the tipper, and the part of the pattern in the first pair of brackets, `(.+?)`, is what is taken as their name. So nothing else in brackets may come before it. In `^(.+?) has (tipped|donated)\b`, the name is the first bracket and `(tipped|donated)` only comes after it.
2. **The lines are tried from the top, and the first one that matches decides.** The lines below it are never tried, so put the most specific wording above the general ones. The starting list does: `^You received a L\$ ?\d+ tip from (.+?)\s*\.?$` for one particular wording, then `^(.+?) has just (tipped|donated)\b`, then `^(.+?) has (tipped|donated)\b`, then `^(.+?) just (tipped|donated)\b`, then `^(.+?) (tipped|donated)\b`. If the last of those came first, "Tamsin Quast has tipped L$50!" would give the name "Tamsin Quast has", which matches nobody nearby, so nobody would be marked.

Examples, with what the Tips tab's test box would say:

| Tip jar says | Line that matches | Tipper |
| --- | --- | --- |
| Tamsin Quast tipped L$50! | `^(.+?) (tipped\|donated)\b` | Tamsin Quast |
| Tamsin Quast has just donated L$20 | `^(.+?) has just (tipped\|donated)\b` | Tamsin Quast |
| Thank you Tamsin Quast for your L$ 25 tip! | `\bthank you,? (.+?),? for (the\|your) (L\$ ?\d+ )?(tip\|donation)\b` | Tamsin Quast |
| Tip of L$100 from Tamsin Quast. | `\btip of L\$ ?\d+ from (.+?)[.!]*$` | Tamsin Quast |
| You received a L$ 100 tip from Tamsin Quast (tamsin.quast) . | `^You received a L\$ ?\d+ tip from (.+?)\s*\.?$` | Tamsin Quast (tamsin.quast) |

A tip only counts when exactly one person nearby has that name, or when the tip jar names the tipper with a link: chat shows the link as their name ("Tamsin Quast (tamsin.quast)"), but it is the account itself, so it always finds the right person. To support a new tip jar, copy one of its messages into the test box, then add a line that matches it, with `(.+?)` where the name goes, above any general line that would match it first.

### Video memory and speed

- **Sharper textures with less video memory.** On graphics cards with OpenGL 4.3, world textures are compressed (BC7) and take about a quarter of the video memory, so more of the scene stays sharp. Each texture is shown as soon as it loads and compressed afterwards in the background, so loading isn't slowed down. Each texture is checked first, and any that would visibly lose quality stay uncompressed. macOS is limited to OpenGL 4.1, so this is off there.
- **Less blurring and re-sharpening.** Texture memory is counted accurately, and the texture budget comes from what is actually free on the graphics card. On Linux it also stays within the system memory that is available.
- **Several viewers at once.** Each running copy gets its own cache folder, and the copies share the texture budget and the graphics card instead of each aiming for all of it.
- **Less memory use,** especially in crowds: unused avatar textures are no longer uploaded, geometry is uploaded through a small staging buffer, and on Linux freed memory is handed back to the system at once.
- **Fewer stutters near some attachments.** Swaying flexible prims and attachments that hide and show parts of themselves (flipbook animations) no longer rebuild the whole attachment many times a minute.

### Fixes

- **Linux:** saved logins are no longer lost when the viewer starts with a different network connection up (wired or wireless) than last time.
- **Several viewers at once:** starting a second copy while another is still setting up its graphics no longer reports that the graphics drivers crashed. That false report also switched every copy to Low graphics.
- **Quick Preferences:** the hover height slider runs from -2 to +2 in steps of 0.02 and can land on 0. It used to run to 3 in uneven steps of about 0.035, and could not return to 0.
- **Linux, release builds:** the file picker no longer stays on screen after Cancel.

## Privacy

Companion Viewer makes the same connections as Firestorm (to Second Life or the grid you log in to, and the web pages you open), less the ones listed below, plus one of its own:

- **The new version check.** Once each time the viewer starts, it asks GitHub's public API for the newest Companion Viewer release (or nightly, for nightly builds) at `api.github.com/repos/lunagloaming/companion-viewer/releases`. It only fetches: it sends no account name, no settings and nothing else about you, and identifies itself only as "CompanionViewer". As with any web request, GitHub sees your IP address. Since GitHub is where you got Companion Viewer, the check is on by default. Ticking "Don't show this notice again" in the notice, or unticking it in Preferences > Notifications > Alerts, turns off the notice and the check together: the viewer then doesn't contact GitHub at all.

Firestorm's own online services for its login page, message of the day and viewer data (`fsdata`) are switched off in Companion Viewer.

## Source and licence

Release builds are derived from Firestorm release `Firestorm_Release_7.2.5.81788`; nightly builds from Firestorm's development branch. Firestorm is by The Phoenix Firestorm Project, Inc., and is itself derived from the official [Second Life](https://github.com/secondlife/viewer) client, whose code has been open source since 2007. All are available under the LGPL; see [doc/LICENSE-source.txt](doc/LICENSE-source.txt), [doc/LGPL-license.txt](doc/LGPL-license.txt) and [doc/LICENSE-logos.txt](doc/LICENSE-logos.txt). Firestorm's own README is kept as [README-Firestorm.md](README-Firestorm.md).

## Building

- [Windows](doc/building_windows.md)
- [Mac](doc/building_macos.md)
- [Linux](doc/building_linux.md)
- [Global Accountant](https://github.com/lunagloaming/companion-viewer/blob/CVRELEASE/tools/slmoney/README.md), the money log app (Node.js and Electron)

### Recommended Linux build environment

Companion Viewer is built on **Ubuntu 24.04 with GCC 14** from the [toolchain test PPA](https://launchpad.net/~ubuntu-toolchain-r/+archive/ubuntu/test), as Firestorm's own Linux builds are and as our published builds are. This replaces the Ubuntu 22.04 and GCC 11 described in Firestorm's Linux guide; the rest of that guide still applies.

On another distribution, build inside an Ubuntu 24.04 chroot rather than with the system's own compiler and libraries. Newer ones build a viewer that may not run elsewhere, or fail to build at all. A chroot needs no root and no virtual machine:

1. Download the newest `ubuntu-base-24.04.x-base-amd64.tar.gz` from [Ubuntu's base images](https://cdimage.ubuntu.com/ubuntu-base/releases/24.04/release/) and check it against the `SHA256SUMS` there.
2. Give your user a subordinate id range in `/etc/subuid` and `/etc/subgid` (most distributions do this when the user is created), then extract the tarball inside a user namespace, so its files belong to that range: `unshare --map-auto --map-root-user tar -xpf ubuntu-base-*.tar.gz -C rootfs --exclude='dev/*'`.
3. Enter it with `unshare --map-auto --map-root-user --mount --pid --fork`, then mount `proc`, bind `/sys` and `/dev`, put a tmpfs on `/tmp` and `/dev/shm`, copy in `/etc/resolv.conf`, bind-mount your source folder at the same path inside, and `chroot` into it. Root inside is your own user outside.
4. Inside, install the packages (apt needs `-o APT::Sandbox::User=root`, since its `_apt` user isn't mapped):
   - `software-properties-common`, then `add-apt-repository ppa:ubuntu-toolchain-r/test`
   - `build-essential gcc-14 g++-14 cmake ninja-build git python3-venv pkg-config`
   - `libgl1-mesa-dev libglu1-mesa-dev mesa-common-dev libosmesa6-dev libpulse-dev libssl-dev libxinerama-dev libxrandr-dev libxcursor-dev libxfixes-dev libxft-dev libfontconfig-dev libfreetype6-dev libunwind-dev libpipewire-0.3-dev libdbus-1-dev libglib2.0-dev libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev libvlc-dev libwayland-dev`
5. Install autobuild in a virtual environment: `python3 -m venv /opt/autobuild && /opt/autobuild/bin/pip install -r requirements.txt` (from the source folder).
6. Clone [Firestorm's build variables](https://github.com/FirestormViewer/fs-build-variables), mount them inside too, and set `AUTOBUILD_VARIABLES_FILE` to their `variables` file. Set `CC=gcc-14` and `CXX=g++-14`.

Then, in the source folder:

```
autobuild configure -A 64 -c ReleaseFS_open -- --ninja --jobs 8 -DLL_TESTS:BOOL=FALSE
autobuild build -A 64 -c ReleaseFS_open --no-configure -- --ninja --jobs 8 -DLL_TESTS:BOOL=FALSE
```

- **Jobs:** allow about 2 GB of memory per job; a full build needs about 64 GB of disk.
- **For your own use:** add `--no-package` to both commands to skip the tarball and stripping. The viewer is then in `build-linux-x86_64/newview/packaged/`; copy that folder elsewhere before running it, since the next build replaces it.
- **Configure flake:** on a fresh build folder, configure sometimes fails with `Could not find COLLADADOM_LIBRARY` or `NDOF_LIBRARY`. Run it again.
- **Sound:** OpenAL. Companion Viewer is not built with FMOD.
- **Global Accountant:** to bundle it, run `npm ci && npm run bundle:linux` in `tools/slmoney` before building (Linux; on macOS it is a separate app, see its [README](tools/slmoney/README.md)). The chroot above has no Node.js, so run this outside it. Without it the viewer builds as usual, without the app.

## Community respect

This project is guided by the [TPV Policy](https://secondlife.com/corporate/third-party-viewers) and the [Second Life Code of Conduct](https://github.com/secondlife/viewer?tab=coc-ov-file).
