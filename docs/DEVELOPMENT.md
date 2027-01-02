# Build and package Enhanced Trucks

Tequila Native PC with VISE 1.1.0 is the primary target. Use the folder containing vise_core.dll and plugins. The native game process runs one level below it. The Tequila migration uses the same EnhancedTrucks.asi as a fresh installation. For recognized legacy bundles, the installer checks the separate SprayGate build and its active shadow during live upgrades. It keeps the MuleRamp filename and previously verified audio. Never package an older integrated binary. The same player ZIP also lists native LMB, VODKA and VODKA Continued.

## Truck workshop

SprayGate 0.36.0 owns the native shop and its item registry. Enhanced Trucks exports `gbw_benson_workshop_v1`. Operations 0–2 check, reserve and release a truck. Operation 3 confirms a live provider. Operation 4 identifies the external shop and operation 5 delegates static preview after disabling truck modules. Keep the gameplay width override independent of shop checkout. Verify the old integrated shop remains the sole provider until the transport plugin switches.

## Build from source

Use Windows x64, PowerShell 7.2+ and Python 3.11+ with pip. Run from the extracted source ZIP or repository root. Build-only mode needs no game or runner.

```powershell
.\Setup.ps1 -BuildOnly
.\Setup.ps1 -BuildOnly -Zig 'D:\Tools\zig.exe' -Sdk 'D:\Tools\VISE-0.8.0\sdk'
```

The first command caches the verified Zig 0.14.1 wheel and [VISE 0.8.0 source](https://github.com/letilav0/VISE/releases/tag/v0.8.0) under `build/`. The second uses local tools. Keep the SDK beside `core/include` and `plugins/vise-menu/src`. The build runs offline host and gameplay tests and writes `build/EnhancedTrucks.asi`.

## Install and verify

```powershell
.\installer\Install.ps1 -Runner 'D:\tequila-win64' -Game 'D:\Games\GTA VI'
.\installer\Install.ps1 -Runner 'D:\tequila-win64' -Check
```

Both player buttons call `setup/easy.py` with the packaged Python 3.12.10 runtime. The shared `setup/launcher.py` lists every detected launcher and asks for a selection and confirmation before sending its root to `installer/Install.ps1`. Native LMB uses the root containing `larp.exe` and `larp_runtime.dll`. Setup can read the game folder from `larp-game-dir.txt`.

With no game running, setup uses the selected runner and installed files. It verifies the receipt or the exact public 0.9.63 plugin hash for pre-receipt installations, preserves unknown files and backs up a recognized legacy Tequila build before upgrading it in place. The `-Check` switch verifies files on disk.

For live changes, verify the current runner process, loaded VISE core and current `enable_plugin_watch=true` log entry. For Tequila check the native child and its VISE shadow ASI. Live uninstall switches to the callback-free `Deactivate.dll`, confirms the new shadow and log entry, then removes owned files. Deleting an ASI alone cannot stop the active generation.

## Ramp warning

On 1.0.2.1 the MB2-10 uses ReverseWarning (0xa91aa87d). The previous engine Reversing event was silent during deployment and timed out into an unrelated recording during retraction. No clip is generated or loaded now. Keep existing audio receipts for rollback and verified uninstall.

BensonWarning.inc matches the moving truck to the vehicle resolved from the component owner at +0x40. RampAudio.inc reuses its +0x68 voice. With an empty handle, give the game first chance to start it, then use the stock start arguments from 0x1951848 with that vehicle’s definition. At 100% leave gain untouched. The original update controls stopping and normal reversing after the request ends.

In the audio.4 session, the first lower and raise both ended with no matching component update. The parked MB2-10 had a configured slot with no live ReverseWarning. Later both movements bound a voice on the same truck. The controller now looks up the vehicle’s own slot before processing pending audio components at 0x51233a0. The counted request at 0x835b70 is paired inside that callback. The stock queue can cancel a pending release on the next pass. No request is retained across unload. A request held by normal reversing takes precedence.

Run ./build.ps1 for the dormant component, two-profile and delayed voice regressions. For live checks distinguish registration (ReverseWarning hook=1, wake=1) from the delay to a resolved voice (voice bound after ... ms). Compare deployment, retraction and reversing on the same MB2-10 inside the cab, behind it and in a distant chase view. Check interruption and targeted reload during motion. Neither log proves audible playback.

## VT pickup, navigation and repeat orders

The first live Sultan at (-2679.51, 4040.07, 23.78) clipped a wall despite passing the floor and corner checks. TransportForecourt.inc now lists eight painted spaces per shop at Wyatt, Vice, Capri and Coastal, measured from the 1.0.2.1 levels.rpf stripe pairs. The nearest measured stripes at Mud Club are 659 m away. At every depot the search can try both sides of a parked vehicle and 24 unmarked positions at 7.5, 13 and 19 m. Telephone orders keep the approach GPS until the vehicle is confirmed and restrict new spawns to the indicated lot. Each candidate is tested in both directions with ground, occupancy, road, two-height perimeter, diagonal, centre line and exit checks. A full lot triggers another search.

At Vice Auto Customs the Sentinel '85 spawned at (-1582.18, 356.33, 2.86) inside a dumpster. The object pool reported an object at (-1582.39, 356.62, 2.77) and a pallet stack at (-1581.15, 354.63, 2.35). Keep painted slots 9773 and 9774 and overlapping unmarked spots out of the search in both directions. The remaining 30 striped bays still need live clearance. Scan across the vehicle and use VISE's object pool on supported hosts. Verify the new car and GPS share the same location on a phone order and after a greeting. Leave map props in place.

The dispatcher names the assigned vehicle in the briefing. The objective uses the locked model throughout the job. Run `python -m unittest discover -s tests -p test_catalog.py` for all 13 locales. Check the objective on screen during loading, after a load comes loose and after completing the next job with a different model.

Run `./build.ps1` for the wall crossing with clear corners, asymmetric model pivots, neighbouring spaces and shop cycling. In game compare each Transport: bay log entry with cargo instance confirmed. Walk from the dispatcher to the car, check the driver door and departure room, and test loading with the truck parked within 30 m of the current marked car. Repeat with the nearest stall blocked, the lot full, a pending spawn during a change of shop and an occupied car during cancellation.

All five depot pins use the title's BLIP_VEHICLE_CARGO (0xC7B47821) with the long-range side mission style 0x3010C163 at stock scale. No custom atlas entries or sprite swaps are needed. On 1.0.2.1 verify each active MapRecord after a switch (refs > 0, pending = 0). Old pink VT entries can remain in the pool with zero references pending disposal. Check actual visibility and selection separately in the pause map and Activities. Each has its own label, route, car and price. The Activities root appends a permanently expanded transport heading and one selectable marker per live offer. The stock tab has no custom nested group API. With no job, open the map and check five distinct marker IDs and title keys after the latest targeted switch. Only the nearest depot streams its dispatcher and car. Greet the dispatcher to lock one job at the four regular sites. At Coastal, target Joey and choose Work. A greeting there must leave the job board open. Verify all offers disappear, then come back after delivery or cancellation. Check repeated switches and turning off VT for duplicates and stale labels.

At Coastal check for an existing cs_joey (CEB6A4F38C4B2053) near (-3081.77, -6612.35, 3.40). Require a living, non-mission cs_joey at the shop. Never assign tasks to, move, or remove a borrowed ped. When the original is absent, wait for streaming and never create a second Joey. Test a late original, an old mission clone, re-entry and a switch with no job. Check option grant, readiness, visibility, selection and acceptance individually. Verify a shop mechanic, focus loss, a busy order, an outgoing call and a second press cannot submit the job. The old world group stayed at 17/17 while Greet was present. Use the standalone lock-on Y definition 83B97C89 with VISE prompt text. On 1.0.2.1 its 0x148-byte definition matches Greet 3770D4D9 except for INPUT_INTERACT_LOCKON_Y instead of POS. Verify the resolved input, both rows on screen and the Work completion independently. Test holding the mapped action across focus changes, changing devices, remapping, and a busy slot.

The 1.0.2.1 POI and vehicle catalogs supply nine locations and five models. See `transport/TransportForecourt.inc` for the eight non-self destinations per origin, the fleet and the quote. Base fare is $600 plus $100 per 400 m of straight-line distance, rounded to the nearest block. Dialogue, damage calculation and bank receipt use the locked quote. Each completed normal delivery advances only that origin’s VehicleTransport key in MuleRamp.ini. Wyatt keeps NextShop, with its original first three destinations. The other keys are MudClub, Vice, Capri and Coastal. Progress is per runner, shared across saves. Debug deliveries and cancellations do not advance it.

Shop POIs supply district names and route pricing. Separate meeting points and unloading lanes provide the map targets. Check ground, dispatcher access, loading space, recovery from parked traffic and delivery boundaries at each site in game. Vice uses the surveyed pedestrian floor in workshop volume 402433. Keep its horizontal coordinates fixed. Model fit is checked before each spawn. A passed catalog or simulation check cannot establish site access or vehicle fit in game.

For pickup and drop markers use [VISE GPS to blip](https://github.com/letilav0/VISE/blob/v1.2.2/docs/gps-route.md) on free slot 2. Check the marker ID, request, active/render readback and visible route separately. Verify stop on cancellation, delivery and target change, with a player waypoint active. A preoccupied slot defers the request. The slot API lacks an ownership token for a takeover by another plugin during navigation.

## Vehicle Dock after a targeted switch

The 1.0.2.1 Tequila dump for PID 8260 shows exception 0xc0000094 at game RVA 0x3de8297. The VM was taking an integer remainder with numerator 1 and divisor 0. With the MB2-10 bed down, the log reached Tow Hook visibility and never reached the detachment request. The VM instruction pointer is consistent with the first `rem` at 0x1dfb76 in `gamemodes`. The handler reads the current tile at 0x1dfb22, then calls 0x166624 again with an empty list argument. This queries the menu anew at 0x16669b and returns zero options for a missing key. The handler uses that count without checking success. The dump lacks the VM stack and menu arrays needed to tell which eligibility check changed or to prove the exact missing key.

Keep the synthetic rows in both click lookups even after visibility expires. Map the chosen index using the lookup layout. Only a previously offered, still eligible load may be released. The offline Dock selector test covers lost parking permission, seat loss, a cached tile after reload, duplicate clicks and a valid request. In game, verify a lowered occupied bed, an interrupted click and another click immediately after a targeted switch. Check the actual disconnect and unchanged bed angle separately.

On 1.0.2.1 the stock Tow Hook also reached the VM with `vm=1` and was still missing on an MB2-10 carrying a car. In `gamemodes.zscript`, vehicle lists built at 0x23e867, 0x23eb0d and 0x23ecb3 call the visibility predicate at 0x1ae66a. Anchor only needs the driver seat. Tow Hook also tests GET_ENTITY_ATTACHED_TO_TOW_TRUCK at 0x1ae88c and DOES_ENTITY_EXIST. A carrier latch does not populate the rope query. Use `vicerpf refs-native <game> 0xC0A55E5736330E13` to check the call sites on an updated build.

Run `./build.ps1` and check the post-build predicate test. After a targeted switch, check `visibility adapter ready`, a list PC with `filter=1`, then `visibility check received confirmed cargo`. The result is restricted to the same truck, load, menu construction thread and predicate within 20 ms. Verify that an actual rope attachment keeps its own entity. Check the displayed icon and confirmation separately. A manual unhook should log `native unhook requested` or `tracked unhook requested` before release. An NPC payment or in-car release does not test the Dock action.

With a confirmed load and stationary deck, check for a separate Tow Hook tile next to the bed tile. On MB2-10, the in-car interaction key 0xa60aa1fa reached the VM at slot 7 with two choices, yet only Anchor was visible. The vehicle catalogue uses Tow Hook 0x98da7b25 in group 0x431b3730. Check the native hook icons, Attached (1) and Detached (0). On both six- and seven-action layouts verify Tow Hook at index 5 and the bed at 6. Verify that Hood and Window retain their actions. Selecting Detached must unhook once, leave the slide position unchanged and remove the hook tile after release. Repeat with a tracked load, an occupied car, a seat change and a delayed release. The VM log only verifies construction. Record visibility and the actual unhook separately.

On Tequila 1.0.2.1 with VISE 1.2.2 the first load registered the vehicle tab. After WardrobeStudio joined the text lookup chain, subsequent truck switches returned `already_registered` at 0x3758ae0 and skipped both menu hooks. Register selection, builder and list as a group. A busy title lookup leaves the native action label in place. Run `./build.ps1` for collision and rollback tests.

With an idle, unloaded carrier and stowed bed, check for `Benson dock: vehicle tab ready` after each targeted switch. Sit in the driver seat, open Vehicle and verify one bed tile, both icon states and the original controls. Match `driver in carrier`, `appended bed`, `lower` and `raise` to the visible transitions. Check the title separately. Avoid switching an instance holding an active order, payment or deployed bed until state transfer is implemented.

## VT Activities and shared UI notifications

On Tequila 1.0.2.1 with VISE 1.2.2, ViceGarage can own the field notification entry at 0x1517F10. The old preflight rejected the entire list in this case. Keep allocator and reset checks mandatory. Use the native list reset and leave the other plugin’s notifier intact. Check the visible choice count separately in this mode.

Run `./build.ps1` for the shared notifier regression and list simulations. With VT enabled and no job, verify a fresh `Activities refresh hook ready` and dispatch marker after a targeted switch. Open the pause map Activities root and match `section last page verified` and the five offer IDs to the map records. Verify visible title, count, focus, selection and no duplicate on reopening. Nested race lists must stay unchanged. Registration alone does not confirm binding.

The Enhanced Trucks debug menu owns route recording, test route selection, diagnostics and Clear transport job. No debug keyboard listener is needed. With a loaded job, request a reset twice. Verify one cleanup, no additional deposit, unchanged depot cursors, cleared VT GPS and no deletion of an occupied or attached car. Check that the next gameplay tick restores offers. Repeat during a pending spawn and after a plugin switch.

## VT dispatcher regression (issue #1)

VT is experimental. By default the plugin skips the Activities hook and hides both VT and the BuckMe test deposit. An existing `[Modules]` value of `Transport=1` alone cannot enable it. For development, `ShowVT=1` under `[Debug]` in the runner's `MuleRamp.ini` exposes the controls on targeted plugin load. The VT toggle uses `[Modules]` → `Transport` and defaults to off when absent. A saved on value takes effect when debugging is enabled.

Run `./build.ps1` to check the settings and both native output pointers in the mock host. For a live check, approach the dispatcher on foot to about 9 m without a job or carrier. With defaults, expect no dispatcher, marker or preview. With VT enabled, check for the preview confirmation and dispatcher readiness without a dimensions fault. Disable VT and check cleanup, then repeat after a targeted reload. A full delivery needs separate verification.

## Player package requirements

Apply these release criteria to every supported launcher and executable variant. Record any gaps separately from passing tests.

- Ship one Windows player ZIP with `Install.bat` for fresh installs and upgrades, and `Uninstall.bat` for removal. Detect the launcher, external loader and game folders. Always ask the player to choose and confirm the launcher, including when there is a single match. Keep every README focused on first-time players. Put changes in release notes and diagnostics in developer documentation.
- With the game closed, require no running process, current log or watcher. Verify ownership and back up the previous version before upgrading. With the game running, switch only this mod and confirm activation or deactivation in the same session. Preserve the working version if the switch is unavailable. Never force a restart, reload all plugins or write offline while session state is uncertain.
- Extract the final ZIP and use its actual buttons in both states. Test fresh install, repeat install, upgrade, removal, repeat removal, reinstall and rollback. Check multiple launchers, a loose game EXE in a parent Downloads folder, protected game paths and junctions, modified files, corrupt packages, session changes and timeouts. Verify backups and confirm that game files, user changes and other mods remain intact.
- Report disk checks, simulation, live registration, bindings and observed gameplay separately. Mark missing live checks as pending.

## Prepare a release

1. Update VERSION, both READMEs, the plugin version, installation guide and changelog. Add a bilingual note under `docs/releases/`. Review the source allowlist in `tools/package_release.py`.
2. Run `.\Release.ps1 -Draft` for an uncommitted working tree. Review `dist/drafts/v<version>-<source hash prefix>/`. Run `.\Release.ps1` on a clean commit for `dist/releases/v<version>/`. Both commands accept `-Sdk` and `-Zig`. Keep earlier builds intact by using a new version or moving unpublished drafts aside.
3. The script verifies the Python embeddable ZIP from python.org or build/deps, extracts the source ZIP, builds it, checks the locale catalog and PE version, verifies both archives and runs installation tests in a mock runner. CI uses the same checks with read-only repository permissions.
4. On a separate test runner, check a first install and an upgrade. Verify the latest ready line, both ramp sounds and stop points, Dock icons, cargo release, basket entry, upper-arm input, partner stay and exit. Check the game language and input glyphs in both modes. Offline checks cannot confirm the final mix or native HUD.
5. When approved for publication, use Release-Notes.md for the release body. Attach the player ZIP, matching source ZIP and SHA256SUMS.txt together. Keep generated game resources, local settings and test logs out of both archives. The scripts do not tag, push or publish.

## VT reset after a targeted switch

A switch during Coastal pickup left marker 384302 at (-3046.984375, -6623.212402, 2.518062) and route slot 2 active. Two resets in the successor logged order zero while the map record still had one reference. A build with the cleanup export passes its own task handle, coordinates and GPS ownership to the next generation. Older builds without this export cannot supply a cleanup record.

Run the transport switch test in every build. Check a refused first removal, delayed route shutdown, reused marker, repeated reset, disabled VT and an occupied car. In game use the menu action with a pickup active, then repeat across a targeted switch. Expect no old objective or route, no payout, unchanged rotation and exactly five current offers with VT on. Verify that player waypoints and other mods survive. Check the actual map after the reset log. The handoff clears task resources and does not resume an order.

## Delivery rectangle

The original Vice target (-1604.9, 355.7, 2.35) returned interior 0 beneath a surface at 8.60 m. The nearest road node was on another level at 12.78 m. Never accept a distant approach without checking it on arrival. The Vice replacement (-1573.958, 357.095, 2.36) and the driveway (-1577.7, 365, 2.35) passed the ground grid and entrance rays in the streamed scene. Recheck for traffic at runtime.

Run the transport switch test for an overhead obstruction, a blocked corner, both entrances blocked, slope, orientation, margin, occlusion and removal. Check the other destinations on site. With the VISE overlay enabled, verify the projected outline reads COLOR_OBJECTIVE (FF74A6 on 1.0.2.1) and follows the ground when the camera moves. Check the HUD submission log separately from the visible frame. The carrier may stop within 25 m. The delivery car must be fully off the deck with all four corners inside a 4.5 x 7.2 m area around the 3.5 x 6.2 m outline. Confirm cleanup on release, cancellation, focus loss and hot switch.

## VT pickup and loaded carrier regression

Wyatt bay 2 reproduced a 56 m detour. The confirmed car was at (-2723.12, 4071.12, 23.75) while the old pickup and stow GPS targeted the dispatcher at (-2680.20, 4034.65, 23.47). Run `./build.ps1` and check the Wyatt pickup and already-secured tests. For normal jobs verify the pickup blip matches the confirmed car before assigning a truck. Parking within 30 m horizontally and 3 m vertically of the current order car enables loading. At Coastal the player can be speaking to Joey 36 m away while the last empty truck is parked by the car. Move the car away from its stall and verify that the pickup blip follows the same entity and keeps the GPS handle. Once the assigned pair is linked, suppress pickup guidance. Stowing advances directly to delivery even outside the pickup radius. Repeat after detachment. At the destination stop for one second, lower, unhook, drive clear and park. Verify exactly one receipt. In-game route and prompt timing require a fresh job.

## Outgoing VT calls

With VT enabled, open Contacts and confirm Vehicle transport. No prior visit, separate app, incoming calls or extra shortcuts are required. On selection, follow the 1.0.2.1 stock CELLPHONE Back events. The All Contacts screen (ac97addb607f6f8b) uses EXIT. Main Contacts (dea641e1e70a0aae) and homescreen_main use TEMP_EXIT_SCREEN. Resolve the current binding under the UI lock and send once per screen. The select record follows VISE 1.2.2 game_ui.cpp PhoneUiEvent. Confirm exit contacts, exit home (if present), home closed and connected separately in vise.log. A stalled exit times out after four seconds. Reopening the phone interrupts the pending action. The nearest depot is selected on connection. The active route, cargo model, quote and per-shop cursor are shared with in-person jobs. From outside streaming range, follow the approach GPS toward the lot. Only a confirmed vehicle can become the pickup target. Test a call while driving, another during a pending preview and a repeat during hauling. Check that the original order keeps its ID, marker and fare. Verify that cancelling before connection, disabling VT and changing characters do not queue a later order.

Run `./build.ps1` for the five-depot and marker handoff fixtures. Check registration in the current VISE session separately from contact visibility, native selection, call completion and the log line `accepted through outgoing contact call`. Repeat toggling VT and switching the plugin. Inspect Contacts for duplicates and confirm that other contacts still work.

The outbound soundbank is Phone_SoundSet_Default (028C8633). The local 1.0.2.1 audio.rpf table 224809cfb0444ed7/eea904bacae41bbe lists Dial_And_Remote_Ring (FBA10395), Remote_Ring (955B80D6), Remote_Connect (48DE476B) and Hang_Up (C45824E7). VISE ends its own call with Hang_Up. Check sound submission and IS_PLAYING separately, then listen in game. RINGING posts an incoming notification in VISE 1.2.2. Keep an outbound handle, update it after Home closes and check mobile state 7. Test on foot and driving, Back before answer, a competing call, timeout, disabling and switching. The mod uses 2.8 s before answer, 0.8 s before dispatch and a 1.8 s response window for new orders. These are timing choices. Verify speech by reading the actual context after submission on each protagonist.

Calling Vehicle transport again during an active job shows Cancel job and Keep job together in the native HUD. Keep job closes the call and preserves the route, fare and cargo. Cancel job ends only the displayed order without payment or cursor advance. Hangup, Back, a 12-second timeout, loss of focus or an order change must leave the job untouched. A repeated Contacts selection is never a cancellation. Verify the next job uses the same route, occupied or attached vehicles remain intact, and the VT GPS clears without touching the player's own waypoint.

## Cable reel straps on the five-reel semitrailer

Version 1.0.2.1 uses prop set 62729C75 (veh_ps_trailers_amb_ext_cargo09) and cargo slot F225A922. In the earlier build, releasing bay 2 or 4 produced a confirmed detach, a secure prompt, then another release prompt without a secure completion. The same reels were back on the trailer. The observed group had lost its 17 members. The player's yellow straps did not return. A parent alone does not confirm a strap.

Match placement IDs from the read-only cargo09 ZMT against both end points of each type-2 rope definition. Read their local Y from rear to front. The original strap keys are C957F625, A417ABA5, 5BD79B2A, 665EB038, 70A244BF. All five definitions have ten points. Only the fourth reel has a second pair of nearby ratchets, at Y 0.771. Both pairs control 665EB038, whose ends are at Y 1.721. Do not infer a sixth strap from the buckle count.

The prop set resolver at RVA 29EA680 leads to the owner at +110, checked against the set identity at +58 and the trailer entity index at +94. The engine iterates this owner at 2E7E487. AEA10 validates object generations without taking ownership of an item set. 2E7CD60 looks up an existing rope by group and key. 2E7C050 is the switch used by the game's rope enable path. Preserve upper bits. Check the task at +28, the live rope at +8 and its back reference at +220. Never pass a vehicle handle in place of a rope. Skip unrecognized builds and groups.

Run build.ps1 with the VISE SDK and Zig. testCableReels covers all 12 handles, the auto-mounted regression, ten release and secure cycles, delayed creation, timeout and a replaced group. In game, separately check the native hold circle, the completion event, the selected bay, present=1 and mounted=1 after securing, and the visible band across the reel. Verify the other four bands stay in place, interrupt a hold, switch sides, change input device and repeat after a targeted reload. A ready log or successful mock does not establish visibility.

## Native yellow tie-downs

On 1.0.2.1, Phantom 3 towing cargo14 (37124911) had yellow straps but the cable-only version skipped it. The set contains twelve tile pallets in six pairs and eighteen ratchets. AE5A8D1B and 7B622727 span the same two pallets. The other five belts each span a different pair. A separate observed set 3107BBD0 has one payload and three straps referencing only ratchets.

Filter the prop-set controller by type 2 and material 91B54A4B. The definition table sample contains 315 straps across 70 layouts. That count describes data, not verified gameplay coverage. Match each attachment to a placement ID and model key, independently of runtime enumeration order. Transform the two end offsets through the owning object to bed space. Multiple straps can reference the same ratchet with metre-scale offsets. Only snap ends within 20 cm of hardware. An unused ratchet can operate a strap within 1.02 m on its side. Ambiguous payloads stay on the vehicle. Never take ownership of all prop-set members.

Run build.ps1 with the SDK and Zig. testFreightStraps exercises paired loads, two belts, offset ends, spare handles, single and ambiguous loads, ten cycles, partial failure, timeout and a replaced group. In game check bound layout=37124911, straps=7, handles=18, grant, native completion and switch=1. On the double row expect changed=0 then 2. Check both sides, interrupted holds, remapping, other interactions and targeted reload. Verify present=1 after securing separately from visual confirmation.

### Untagged trailer regression

A tracked trailers vehicle followed by _ADD_PROP_SET_FOR_VEHICLE(37124911) had 30 objects and seven active ropes in slot 1 but no prompt grant. Its +9C field was zero. A population vehicle with 3107BBD0 had F225A922 there. Compare the actual +94 vehicle owner and the rope manager identity, then validate placement, model, rope layout and member count. The optional tag cannot determine ownership. testFreightStraps covers both forms, wrong owner, invalid counts and grant on both sides. The reload scan checks selection at the anchors and resumes monitoring explicitly released cargo without issuing any input. A grant and player-visible prompt still require a player at the bed.

## Transport point inspection

With VT enabled in the debug menu, turn on Show all pickup and delivery points. Inspect point selects All or one code. D01–D09 follow the delivery approach table and the active job's checked replacement. P01–P30 follow the painted stall data with the Vice service exclusion applied. Y01–Y24 are unmarked search centres around the Mud Club meeting point. The two orientations of each centre share one marker. Cars alongside parked traffic, shifted entrances and fallback scans depend on the live job. The actual order retains its own target and navigation. No mission starts from the inspection controls.

Check D03 and P14 separately at Vice. Both use the same stripe pair. With All selected, verify 63 unique inspection labels in the live map pool, five separate offers while idle and unchanged player navigation. Check ground overlays within 75 m and filter changes, disable and re-enable VT, reset a job, then switch generations. The script transfers only owned handles, labels and coordinates for cleanup. The preview defaults off and the optional one-shot local event EnhancedTrucks.VT.Survey.<PID> enables it on the next load. The event requires the debug module. Registration, map records and submitted HUD lines are separate checks. Confirm legibility in the game before signing off.

### Pipe loads that reattach after release

On layout 62FB20DA, FF648B86 and 11272F0B both span placements 9 and 10. 229AD1F2 and 57C33C46 span 7 and 8. 3FE30C92 and 61A25010 span 0–2. Five releases produced 0, 2, 0, 2, 0 immediate detaches. The last belt on 0–2 was still present. A later parent check found all seven attached to the original trailer despite the four loose bundles having no active tie-down. The two attempts to secure FF648B86 subsequently timed out. The collision leading to the reported forklift damage was not recorded.

Use build.ps1 and Release.ps1 -Draft. testFreightStraps and testCableReels simulate a delayed bed attachment, mode 1 vs a missing instance, a change of owner, group replacement and interleaved secure/timeout. In game, record the switch receipt separately from the later free-after-settling report. The latter requires physics, collision and no parent. Check for a later relatch after boarding the telehandler, switching focus and hot switching the plugin. Lift the load off the original bed and check that the fork, other cargo and the new parent are unaffected. A log or a successful mock cannot establish a clean physical lift.
