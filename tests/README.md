These tests compile the application's stream lifecycle, frame parser, and the
pinned codec's CPU bitstream parser. They require CMake and a C++17 compiler, without
DirectX, FFmpeg, vcpkg packages, or an Xbox.

```sh
git submodule update --init --recursive
cmake -S tests -B tests/build
cmake --build tests/build --config Debug
ctest --test-dir tests/build -C Debug --output-on-failure
```

Tests cover both wire framings, padding removal, delivery to the codec parser,
lost packet recovery, protection of the coarse wavelet levels, malformed frame
rejection, and parser reuse after a failed or partial frame. They do not verify
the D3D12 decoder or console playback.

The stream session tests cover repeated reconnects, cancellation before queued
startup, disconnect during startup, and cleanup after startup throws. They use
the same session state and synchronization as `MoonlightClient`.

The Orbit navigation tests cover the Hosts / Library / Settings tab order,
wrapping, unavailable tabs, and trigger paging through empty, refreshed, short,
and long game lists. To run just these tests without initializing submodules:

```sh
c++ -std=c++17 -Wall -Wextra -Werror tests/OrbitNavigationTests.cpp -o /tmp/orbit-navigation-tests
/tmp/orbit-navigation-tests
```

The artwork tests cover rapid selection changes, out-of-order image loads, page
exit and re-entry, independent logo/background decodes, missing logos, and
conversion of the Windows artwork cache paths to app-data URIs:

```sh
c++ -std=c++17 -Wall -Wextra -Werror tests/OrbitArtworkTests.cpp -o /tmp/orbit-artwork-tests
/tmp/orbit-artwork-tests
```

The host card tests cover the per-PC accent palette (stable mapping, palette
bounds, no duplicate colours) and the waiting-state copy for Checking, waking
countdown, wake timeout, offline, and online:

```sh
c++ -std=c++17 -Wall -Wextra -Werror tests/OrbitHostCardTests.cpp -o /tmp/orbit-host-card-tests
/tmp/orbit-host-card-tests
```

The recents tests cover the Library shelf's relative "last played" labels, the
recently played ordering (running app first, most recent next, never-played
keeping their alphabetical arrival order), and jump-to-letter bucketing:

```sh
c++ -std=c++17 -Wall -Wextra -Werror tests/OrbitRecentsTests.cpp -o /tmp/orbit-recents-tests
/tmp/orbit-recents-tests
```

The stream UI tests cover the failure-reason mapping for the loading screen
(libgamestream, moonlight-common-c and socket codes, with the raw message as a
fallback), the played-time formatting for the end-of-session card, and the
"show summary?" decision that skips short sessions and error disconnects:

```sh
c++ -std=c++17 -Wall -Wextra -Werror tests/OrbitStreamUiTests.cpp -o /tmp/orbit-stream-ui-tests
/tmp/orbit-stream-ui-tests
```

The UWP event routing and visuals need a Windows or Xbox build. Check these paths
with a controller at the console's supported display sizes:

- Launch with no autostart host, an offline autostart host, and an online autostart
  host. Focus starts on the first host card when staying on Hosts, or Add host
  when the list is empty. A successful automatic connection still opens normally.
- On Hosts, check the centered "Which PC?" picker, round focus ring, scrolling
  through a long PC list, Add PC, and the first-run checklist with no saved PCs.
  Menu opens Settings. PC options and Wake hints appear only on a focused PC,
  and the A hint matches Add PC, Pair, Open library, or Options.
- Use LB / RB from the shelf and settings controls. They switch the centered top
  tabs in the displayed order. Check the green Library underline, the white
  selection pill on Settings and PC settings, and the regional clock.
- On Library, check the Play or Resume action, the green focus ring, and the
  stream profile at 80%, 90%, and 100% interface size. Down moves to the shelf,
  Up restores the featured game. With no play history, check the Your library
  label. Test one game, six recent games, and a long list. A on All games
  enters the alphabetical grid. LT / RT page it, View jumps by letter, and B
  returns to the All games tile. B again returns to the original PC picker.
- In PC settings, focus or select App settings. General, Display, and Input
  options appear in the same page. Left returns to App settings in the section
  list, and selecting Video returns to the PC's stream options. Check that the
  calibration outline appears only while adjusting display options, and that B
  returns directly to the Library. App options must also save when leaving via
  Hosts or LB / RB.
- Open a dropdown or dialog and use the controller. Page navigation must leave
  the popup in control, and B must close it normally.
- Open Add host, retry a failed address, pair a host, view host details, test a
  connection, and open host/game action menus. Check the shared dark panels,
  rounded corners, white focus rings, and readable disabled states.
- Close a running app from the library, close and launch another, and close from
  the stream menu. Each progress dialog uses the same Orbit layout.
- Highlight games with the controller and pointer. Square covers stay on the
  shelf, logos replace the hero title after decoding, and wide artwork fills the
  background. Check wide and tall logos for preserved proportions and readable
  controls at each display size.
- Browse rapidly across games, including artwork that has not loaded yet.
  Stale logos and backgrounds must never replace the current game. A game with
  no logo keeps its title, and missing or broken backgrounds leave the dark
  page. Check a game with only one artwork type and a build without an API key.
  Leave while images load, then return and confirm cached artwork still loads.
- Check the 180ms page arrival, 160ms card focus, 80ms press / 120ms release,
  180ms dialog opening / 130ms dismissal, and 120ms dropdown opening / 90ms
  dismissal. Navigation and clicks must remain immediate during these effects.
- Turn off Windows/Xbox system animations and repeat these interactions. Pages
  and artwork change immediately, focus and button scaling are suppressed, and
  dialogs and dropdowns appear and dismiss without animation. Re-enable the
  setting and check again, including after resuming the app.

The development-package workflow also accepts `ui_smoke_tests=true`. This defines
`ORBIT_UI_TESTS` and includes the opt-in native test runner. Normal builds omit
the runner. On an Xbox with a paired online host, upload an empty
`LocalState/orbit-ui-smoke.request` file through Device Portal, then launch the app.
The runner consumes that request and writes flushed UTF-16LE checkpoints to
`LocalState/orbit-ui-smoke.log`. It uses the actual pages, button automation,
dropdowns, Add host dialog, progress dialog, action menus, and rapid shelf focus,
then repeats Library/Hosts/Settings navigation three times. Independent checks
report failures and continue, with a failure count at the end. A failed
prerequisite such as a missing page or open dialog stops the run. The last
checkpoint stays available if a later XAML event crashes.
It checks the picker hints and top-bar clocks, and opens the Library directly
without triggering a PC's autostart game. It does not change dropdown selections
or start a game. It opens the local PIN prompt, checks masked input and validation,
then cancels it and verifies that the field is cleared. The request file and
`orbit-ui-smoke` launch argument skip PC autoconnect and Remote Input connections.
Only the explicit `orbit-ui-smoke-input` launch argument adds a live Remote
Input check if the host advertises it. That check cancels synchronously on
readiness before sending keys and checks cleanup and temporary fixture erasure.
Controller button routing,
streaming, and the system reduced-motion setting still require console checks.

The wake/sign-in tests cover three consecutive responses, service flapping,
real elapsed timeout, cancellation, fresh retry state, exact Desktop matching,
and preserving existing sessions. They run as `orbit_wake` in CTest.

The `pc_pin` suite checks Remote Input identity matching, PIN validation and
leading zeroes, a complete lock-screen dismissal before the 1.5-second delay,
clearing partial input, matching key-up events, exactly one submission, transport
failure and cancellation without a retry, releasing Control on cancel, and
overwriting the temporary PIN buffer. The input-only client uses the normal
protocol library with stub media callbacks, without a video decoder/audio player.

Wake/sign-in console verification still requires Windows, Vibeshine, and Xbox:

- With Windows locked, choose Sign in to PC. Enter the PIN in the Xbox prompt.
  Test both the wallpaper lock screen and the already-visible PIN field, including
  a partially entered PIN. Verify that dismissal happens before the digits arrive.
- Cancel before submission, during connection and during dismissal. Do not type
  a real PIN into an unlocked PC. Check that Cancel waits for cleanup, the prompt
  cannot start two deliveries, and no PIN is persisted or logged.
- Check PIN sent, an incorrect PIN, dropped transport and an unavailable Remote
  Input entry. No result is automatically retried or reported as a confirmed
  Windows unlock. View PC sign-in must remain available after cleanup.
- With a game running on the host, PIN delivery explicitly launches Remote Input
  alongside it, rather than resuming or quitting the game.
- Choose View PC sign-in. The keyboard appears after the first streamed frame,
  including when the normal keyboard setting is off.
- Test PIN and password sign-in, Tab, Enter, Backspace, Shift and symbols, a
  physical keyboard, pointer movement and LT click. No credentials appear in
  application logs or saved state.
- Hide/reopen the keyboard with B and View + Menu. Closing it with a modifier
  selected must release the modifier. Test another ordinary game stream after
  sign-in to check that cached keyboard and session state were reset.
- Sleep the PC and press X on Hosts. A stable service opens sign-in once. A
  timeout permits retry. Leave Hosts or remove the PC during wake and verify
  that a late response never opens a stream.
- With an autostart game configured, wake still opens the PIN prompt first. In
  the streamed fallback, sign-in resumes a running game without quitting. Open
  library leaves that session running and skips the played-time summary.
- Remove/rename Desktop with no host session running. The app explains how to
  add Desktop and keeps the library usable. Test a host app-list fetch failure.

The `wake_on_lan` tests use the production packet/MAC/prefix helpers. They cover
host `10.0.0.3` and MAC `04:42:1a:0a:5c:07` on an Xbox interface at
`10.0.0.42/24`, asserting the exact `10.0.0.255` broadcast and 102-byte magic
packet. They also cover /16, /23 and /25 prefixes, overlapping adapters, missing
or invalid prefixes, off-subnet hosts, ports 7 and 9, and rejection of hidden,
empty, malformed, multicast and broadcast MACs by the shared setter guard.

On Windows/Xbox, check that an HTTPS-to-HTTP serverinfo fallback and a discovery
refresh leave the saved MAC unchanged. With the test PC in S3 sleep and Xbox on
the same /24 LAN, verify wake packets reach `10.0.0.255:7` and `:9`, then verify
that the PC wakes. These hardware and WinRT integration checks are not covered
by portable CTest.
