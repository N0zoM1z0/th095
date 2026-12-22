# Position independence in TH095

A TH095 build is position-independent at link time when code and data can move
within the executable and each reference still reaches the intended function,
object or member. ReC98 replaces absolute addresses with symbols so source
changes can move code and data safely. TH08 checks this by reversing the game
object order, inspecting the new addresses and exercising the affected paths.
[ReC98 definition](https://rec98.nmlgc.net/faq#pi-what)
[TH08 acceptance checks](https://github.com/N0zoM1z0/th08/blob/55e4aad7/docs/POSITION_INDEPENDENCE.md)

The product under test is the normal VC7.1 Windows i386 PE. A symbolic COFF
relocation can resolve to an absolute address in that PE; the linker must
recompute it when the symbol moves. Target ABI member offsets and serialized
file offsets have separate layout contracts. ASLR and future port products
are not part of this link-time test.

The TH08 checks have direct counterparts here: the two maps and COFF audit
check [symbol destinations and initial data](#current-windows-i386-link-audit);
[the ANM, replay and EnemyInf cases](#shared-storage-and-reset-boundaries) check
shared storage and copy limits; and the [archive](#complete-attract-mode-cycle)
and [disk](#loose-file-playback-through-replay-browser) paths exercise both
link layouts against retail. The semantic batches replay their affected
exact units separately.

## Current Windows i386 link audit

Rebuild the normal product, then run the audit:

```bash
python3 scripts/build-whole.py
python3 scripts/audit-link-layout.py
```

The script reverses the game objects for a second link and follows every
game relocation in both images. It also solves each symbol's address from the
retail code that the normal objects reproduce. One symbol with two retail
addresses, two writable objects over the same retail storage, or different
initial data fails the audit.

The two links alone cannot find a variable that should not exist, because it
moves correctly in both. The first run of the retail comparison found:

- `Controller::GetInput` tested a private `g_ControllerInputEnabled`, always
  one. The operand at `0x004C45F0` is `g_GameWindow.windowIsActive`, which
  `CreateGameWindow` and `WM_ACTIVATEAPP` write. Retail skips keyboard polling
  while the window is inactive.
- `g_AnmGameSpeed` started at one instead of zero.
- `PhotoPlayer::LoadSht` called `cos`; retail calls `sin`. The ledger had
  recorded `__CIcos` at the address of `__CIsin`, so the unit still compared as
  exact. Both give `0x3F3504F3` after the float store. `validate-tracking.py`
  now rejects a symbol with two destinations.

The rest of this section records the earlier SEM-680 audit, which also covered
the library members.

The SEM-680 audit uses the same 88 game objects and 270 archive members in
both links. The second link reverses the game objects and preserves library
order. The comparison checks all 908 game code sections, 843 initialized
sections, and the table that registers 15 game initializers and the CRT cookie
initializer. All 11,405 code references and 639 initialized-data references
resolve in both links; all 639 initialized-data destinations move.

The archive audit checks 1,649 code and 1,953 initialized sections,
including 7,748 code and 1,007 initialized-data references. Four D3DX
vector constructors are superseded by a game COMDAT in both links, and
both PNG warning symbols lead to the same one-byte return stub. Swapping
the recovered private D3DX addresses produces 16 mismatches. The audit reuses
the 270 archived COFF members from SEM-525 after checking the current map
member lists, and regenerates the diagnostic links against the current objects.

All 172 imports retain their DLL and symbol or ordinal, and 127 IAT
slots move. The game object scan finds six in-range immediates, all uses of the
mask `0x00400000`. The current PE/map pairs are in
`build/position-independence/bullet-control-word/{regular,reordered}/` and the
checks are under `.analysis/bullet-control-word/`.

The earlier `d330ef8` layouts completed the three built-in replays in Wine.
At all 8,127 input indices in each layout, the sampled score, position, RNG and
camera fields agree with the retail traces. Demo0 starts its integer
stage timer at index 30 in both layouts and at index 27 in retail, before
the first photo at index 275. The three-tick offset exceeds the earlier
two-tick comparison threshold. Demo1 starts its timer at index 37 in
all three traces. Demo2 starts at index 33 in the regular link and 34 in
retail and the reversed link. Timer differences stay constant after
both timers start.

A separate normal COFF comparison covers 678 units with the retail
instruction layout. It checks 3,471 writable references, 2,554 known
calls and 758 floating literals. The PhotoStage store now follows the
same window byte as WinMain in both links. The earlier artifacts are
under `.analysis/pi/photo-capture-redraw/` and
`build/position-independence/photo-capture-redraw-audit/`. SEM-525's link
checks and PE/map digests are under `.analysis/pi/loose-replay/`. SEM-526
recompiled `ResultScreen.cpp`; its two linked images retain those mapped
sections and addresses byte for byte.


## Checking a storage owner

1. Establish the target's actual destination using the instruction, operand
   width and independent producers or consumers.
2. Compare that destination with the normal COFF symbol and addend. An exact
   recipe can reproduce the target with a comparison-only base address, so
   inspect the normal object even when its instruction bytes compare.
3. Link the existing normal objects in regular and reversed order. Preserve
   the library order and write a separate PE and map. Check that the relevant
   functions and objects moved and that their linked operands follow their
   symbols. Verify any initialized data and bulk-operation range relied on
   by the affected paths.
4. Exercise both layouts with the affected runtime path. Replay the relevant
   exact units separately with their full extents and relocations.

## Supervisor storage

Window creation publishes the HWND at retail 0x004C46B8. The MIDI device
opens with the value from that same slot. The previous normal link read
`g_Supervisor + 0x44`. Its comparison recipe reproduced the original using a
base shifted by four bytes. Both profiles now address the actual
`Supervisor::gameWindow` at +0x48.

File reads, writes and replay file handles use `criticalSections[2]` at
+0x694 and `criticalSectionLockCounts[2]` at +0x70E. The implementations and
their exact comparisons now use the same Supervisor symbol and member
addends. The lock and count changes keep their target instruction order.

SEM-460 routes every backbuffer clear-color client through
`Supervisor::backbufferClearColor` at +0x7B8. The fifteen operands
follow the field from 0x004DB208 to 0x004D58B0, and the normal link
no longer registers a reference initializer for it. Both layouts
match retail's script publication, card save/clear/restore and the
D3D clear arguments. See
[SEM-460](SEMANTIC_HISTORY.md#sem-460--use-the-supervisor-backbuffer-clear-color).

Log and Fatal use `criticalSections[3]` and
`criticalSectionLockCounts[3]`. Both links resolve the four array-base
references and the eight count-byte references through Supervisor.
The count moves from 0x004DB15F to 0x004D5807. The append, fatal-latch
and flush probes agree in both layouts. See
[SEM-463](SEMANTIC_HISTORY.md#sem-463--share-the-logger-critical-section-and-count).

## Controller configuration bindings

The two groups of three saved mappings belong to live controller slots 0 and
1. SEM-391 removes the separate mapping allocation and routes configuration
initialization, loading and the Options commit through those members. The
array moves from 0x004D3358 to 0x004E12B0 in the reversed link. All 65 binding
operands in the three normal functions follow the array and their member
addends. Both layouts load and edit the same bindings as retail, and the
controller reader uses the edited binding on its next call.

## Replay input ownership

SEM-491 puts the replay history and its counters inside the actual
controller slot. The replay driver, player and camera use slot zero;
the replay driver also reads the FPS sample inside Supervisor. Both
normal links resolve 48 slot references and two FPS references to the
same fields after relocation. The slot array moves from `0x004D12E0`
to `0x004DF220`.

The original and both linked layouts agree on live-repeat clearing,
history updates, six-byte recording and playback, FPS saturation and
the recording allocation bound. The x86-64 component test verifies the
history update and slot layout. See
[SEM-491](SEMANTIC_HISTORY.md#sem-491--give-replay-input-history-to-the-controller-slot).

## Windows i386 link experiment

`scripts/build-whole.py` links the regular PE and emits a map. The second
link used the same objects and flags, with the game objects in reverse order
and libraries in their original order. The two maps show these moves:

| Symbol | Regular | Reordered |
| --- | ---: | ---: |
| `g_Supervisor` | 0x004DCBA8 | 0x004D7178 |
| `MidiDevice::OpenDevice` | 0x004263E0 | 0x004348F0 |
| `FileSystem::OpenFile` | 0x0041C960 | 0x0043F9A0 |
| `g_SharedOpenFileHandle` | 0x004B9308 | 0x004BA6C8 |
| `g_AnmTexturedVertices` | 0x004BF0C8 | 0x004F5408 |

The 126 checked DIR32 operands in eleven functions resolve to their map symbols
and COFF addends in both links. The file lock relocation uses the array base
at +0x664 and the code selects element 2. The count uses +0x70E directly.
The shared file handle starts at `INVALID_HANDLE_VALUE`. ANM speed starts at
zero and Supervisor startup sets it to one.

The file-lock client opens and writes a file, reads it back and checks the
lock count and its neighbors in both layouts. The reordered ANM alignment
and viewport clients also pass under Wine. The local experiment is under
`build/position-independence/` with the recipe and outputs under `.analysis/pi/`.

A literal scan of all 88 normal game objects found six unrelocated 32-bit
instruction operands in the target image range. Each is the mask 0x00400000
used in bullet, enemy or ANM flags. The scan found no aligned address candidates
in the initialized COFF data sections it examined. Whole-image PI still
requires validation of the other initialized data, runtime paths and linked
libraries.

## Expanded normal link coverage

After SEM-360 the two normal links resolve the controller capability store
and pointer in `SetupDInput` to `g_Supervisor + 0x1C`. The method moved from
0x004241F0 to 0x004381E0 in the reordered PE.

The broader check pairs the normal object code with both linked PEs for
643 configured units. It validates 9,746 named DIR32 and REL32 operands
against the maps and COFF addends in both links. Of these, 9,566 follow a
destination that moved. The remaining map coverage includes 827 operands
with private or unpaired symbols and 55 units without a unique linked
symbol. The linked libraries and remaining initialized-data contracts
still need their own checks.

The regular and reordered SEM-360 executables both reached the title menu,
accepted confirmation into Mission Select and started scene 1-1 under
Wine/Xvfb. Captures show active enemy and bullet updates. For this test each
executable was staged beside the two original data archives because
`CPbgFile::GetFullFilePath` resolves archive paths from the executable
directory. The first launch placed the archives only in the working
directory and the original executable also failed that setup. Local captures
are under `build/position-independence/windowed-regular/` and
`build/position-independence/windowed-reordered/`.

The SEM-363 regular and reordered builds also exercised a complete capture in
scene 1-1. The stage owner pointer moved from 0x004D76D8 to 0x004DCF28. Both
captures reached slot 10, written as a 208-by-156 temporary photo. The capture
header and saved slot agreed on dimensions, and both runs published a photo
VM and timestamp. This exercises the empty-comment path. The local read-only
probe and screenshots are under `.analysis/pi/photo-layout-runtime.py`
and `build/position-independence/photo-{regular,reordered}/`.

## Game object sections in both links

After SEM-363, a COFF section comparison covers all 929 code sections in the
88 game objects. It compares the nonrelocation bytes and resolves 11,502
relocations in both images. Of those references, 11,297 follow a moved
destination. The remaining references include the absolute
`__except_list` offset used with the FS segment.

The comparison also covers 844 initialized game sections and their 639
relocations, all of which have moved destinations. These sections include
the exception metadata reached through private code references. The ten
`.CRT$XCU` contributions register all seventeen game initializers in each
link. The only additional entry is the CRT security-cookie initializer.
There are no mismatches in these comparisons. The section-by-section
experiment is under `.analysis/pi/check-linked-sections.py`.

The SEM-421 repeat covers 925 current game code sections and 11,474
code references. Of these, 11,273 follow a moved symbol. It also verifies
all 639 references in 844 initialized sections, all with moved destinations.
The two initialization tables register the same sixteen game initializers
and the CRT security-cookie initializer. See
`.analysis/pi/ecl-movement-operands/whole-game-link.log`.

The SEM-460 links register fifteen game initializers and the CRT security
cookie initializer after removal of the clear-color reference. Both links
agree at all 11,444 code references and 639 initialized-data references in
the game-object section audit.

A retail comparison checks 645 normal functions whose complete decoded
instruction layout matches an accepted target extent. In that set, 2,849
writable operands map consistently between retail and normal storage.
The 2,171 checked calls reach their named callees, and 559 floating-point
references carry the retail literal bytes. See
`.analysis/pi/ecl-resolver-owner/normal-coff-leads.py` for the recipe
and `.analysis/pi/supervisor-clear-color/` for the results.

## Scene loading and capture against the original

SEM-368 corrected the scene loader's BGM wait to use
`g_SoundPlayer.commandQueue[0].opcode`. Its linked operand follows the
owner at +0x1F88 in both layouts. The target's WAV configuration under
the local Wine setup left opcode 1 pending at 0x004C6E70. With music
disabled in the isolated configuration, retail and both reconstructed
layouts entered scene 1-1 and saved a temporary photo.

The retail photo was 256 pixels wide while the two pre-fix builds produced
208 pixels. SEM-369 corrected the camera's viewfinder base size from 48
to the target's 96. Both layouts subsequently produced a 256-pixel photo.
The height was 191 or 192 pixels in the individual runs. These were
live keyboard samples at different frame timings.

The latest no-music samples from retail and both link orders captured
a 256-by-191 temporary photo. With WAV music enabled on this Wine setup,
the rebuilt loader now waits on the same pending opcode 1 observed in
retail. In both runs, the gameplay load bit stayed set while the command
was pending. The experiments use separate executable and configuration
copies under `build/position-independence/`.

## Linked library objects

The SEM-423 maps name 270 archive members from the pinned VC7.1 CRT and
SDK. The current comparison pairs 1,649 code and all 1,953 initialized-data
sections. All 7,748 code references and 1,007 initialized-data references
resolve to the COFF symbol and addend in both normal link orders. Of these,
7,391 code references and all 1,007 initialized-data references follow a
moved destination. Five input code sections have zero relocation slots. Four
are duplicate COMDATs whose definitions come from the game objects. The
regular link folds the one-byte PNG warning stub into a body from another
D3DX member. Both PEs retain the same return instruction for the symbol.

Diagnostic links with `/DEBUG` and the same optimization flags produce
PDB section contributions. Archive member, section size, characteristics
and the raw COFF CRC identify private initialized contributions. Identical
exception records are disambiguated by their outgoing references to code
already paired independently. The corresponding normal PE bytes are
checked using the map's subsection bounds and symbol displacements. Private
zero-initialized allocations are paired by member and layout, with the
same `.bss` range and symbol coordinates in each normal/diagnostic pair.

Two identical D3DX allocations need individual symbol names. A second
diagnostic link changes the storage class of those two symbols in a scratch
copy of the SDK archive so the map publishes both addresses. All four
mapped sections have identical RVAs, sizes, flags and bytes in the diagnostic
and corresponding normal PE. Swapping the two recovered addresses triggers
16 comparison failures across the pair. The local recipes are
`.analysis/pi/link-library-pdb.py`, `.analysis/pi/link-library-public-probe.py`
and `.analysis/pi/library-pdb-anchors.py`. The SEM-423 outputs are under
`.analysis/pi/ecl-bullet-descriptor/`. The current pair retains the same
172 import identities from nine DLLs, with 127 initial address-table slots
moving.

A literal sweep of the 270 linked archive members found two code immediates
in the retail image range. One controls DDS flags and the other masks CPU
features. The aligned data hits are strings or character tables.

## Attract-mode replay and PE imports

The retail executable and both SEM-373 links played the original
`demo/demo0.rpy` from the game archive under Wine/Xvfb. The replay is
scene 3-6 with seed 29856 and a 16,266-byte input stream. All three runs
released the replay manager after frame index 2711 and finished with
score 52930 and six photos.

Read-only process samples compared the two stage timer fields, score,
three player coordinates, RNG seed, camera mode and charge, photo index,
photos taken and photo limit. Retail and the regular link agreed at all
2,712 frame indices including startup index zero. The first reordered
run agreed at 2,710 sampled indices. A second run captured all 2,712 and
agreed with retail at each one. The final SEM-375 PE files match all four
mapped sections of the respective regular and repeated reordered test
images, including their RVAs and sizes. The recipe and traces are
`.analysis/pi/demo-replay-trace.py` and
`build/position-independence/demo-{retail,regular,reordered-repeat}/trace.json`.

The same pair of PEs imports 172 names or ordinals from nine DLLs.
The import lookup and initial address tables agree within each image.
127 address-table slots change RVA without changing their DLL and
name or ordinal.

## Complete attract-mode cycle

The same SEM-375 products played all three archive replays in one unbroken
title-menu cycle under Wine/Xvfb. The retail build and both reconstructed
link orders released the replay manager after every replay. Sampling covered
every input index, including index zero, for 8,127 frames.

| Replay | Scene | Frames | Final score | Photos |
| --- | --- | ---: | ---: | ---: |
| `demo/demo0.rpy` | 3-6 | 2,712 | 52,930 | 6 |
| `demo/demo1.rpy` | 2-1 | 2,331 | 46,530 | 5 |
| `demo/demo2.rpy` | 7-1 | 3,084 | 282,950 | 8 |

Score, position, RNG seed, camera state and capture fields agree across
all three executables at every sampled index. The two stage timer fields
can differ by one tick. Relative to retail, both rebuilt links were one
tick behind in demo0 and one tick ahead in demo1 after the opening frames.
In demo2 the regular link agreed with retail and the reordered link was
one tick ahead. The earlier demo0 runs matched both timers using the same
mapped PE bytes. In the full-cycle samples the difference starts with the
first advancement of the stage timer.

The sampler and traces are `.analysis/pi/demo-cycle-trace.py` and
`build/position-independence/demo-cycle-{retail,regular,reordered}/trace.json`.

[SEM-524](SEMANTIC_HISTORY.md#sem-524--share-title-attract-mode-state)
checks the title state that schedules these replays. Both zero-initialized
fields move with `g_TitleAttractState` from `0x004D4498` to `0x004DDE60`.
All eleven linked operands retain their field destinations. The focused
fixture checks the idle threshold, input and title-entry resets, and the
0 → 1 → 2 → 0 rotation against retail.

A second demo0 sample compared startup after SEM-376. Retail, regular and
reordered links first advance the stage timer at replay indices 27, 26 and
28 respectively. Each advances on the index where the active menu clears,
then advances once per index through the end of the sample at 100.
`PhotoGameTask::Update` tests the active-menu slot at retail `0x00418194`
and returns before advancing the timer while the menu remains active. The
gameplay-loading bit was clear throughout the sampled window.
The ten gameplay fields still agree at every index. The local recipe and
traces are `.analysis/pi/demo-startup-menu.py` and
`build/position-independence/demo-startup-menu-{retail,regular,reordered}/trace.json`.

SEM-379 removed the nested PhotoInf display lifetime. After rebuilding,
both links completed demo0 again with all ten gameplay fields matching
retail at all 2,712 indices. The stage timer first advanced at index 28
in the regular link and 29 in the reversed link, compared with 27 in
the retail reference. The new PE comparison covers 927 game code
sections and 11,500 code relocations. All 639 initialized-data relocations,
8,755 library relocations and 172 imports also pass. The traces are under
`build/position-independence/photo-overlay-owner/demo-{regular,reordered}/`.

## Loose-file playback through Replay Browser

[SEM-525](SEMANTIC_HISTORY.md#sem-525--give-replay-playback-its-selection-storage)
reuses the bundled scene 3-6 replay as numbered file `th95_01.rpy` in a
private test directory. In Wine, keyboard input opens Replay Browser, selects
the disk file, and confirms the return after the result appears. The
source flag stays on the loose-file lane. The original and both link orders
reach 52,930 points and six photos, release the playback manager after
confirmation, and return to the browser.

Both links match retail on all 26 compared fields at each of 2,712 input
indices, including position and camera float bits, RNG, photo and input
history. The separately sampled stage timer starts at index 28 in retail
and the reversed link, and index 29 in the regular link. It has a few
isolated one-sample differences in addition to that start phase. The PE/map
pairs and live traces are under `build/position-independence/loose-replay/`.

### Replay on the current links

Retail and both SEM-680 links played the same scene 3-6 file through the
Replay Browser in Wine. All 26 gameplay and input fields matched at all
2,712 indices, including the raw float bits. All three reached 52,930 points
and six photos, released the playback manager and returned to the browser.
The separately sampled stage timer first advanced at indices 20, 24 and 19
in retail, regular and reversed order. Once both timers were running, the
regular link stayed four ticks behind retail and the reversed link stayed
one tick ahead.

A first asynchronous sample in the reversed link saw capture counter 2 at
index 1643, after the score rose to 37,530. The same in-flight state is
observable inside `PhotoStage::Update`: the score is published before the
counter is incremented. A repeat on the same reversed PE used a hardware
execution breakpoint after the calc-chain return to sample finished
updates, without patching the executable or relaxing the field comparison.
At index 1643 it read 37,530 and counter 3, matching both other images.

The trace comparison is `.analysis/bullet-control-word/compare-boundary.py`;
the PE/map pairs and traces are under `build/position-independence/bullet-control-word/`.
The runs used one draw per three calculations, a 20% quota on one pinned
CPU, and a 384 MiB memory limit. The replay used the normal VC7.1 Win32
product; the experimental native runtime has separate evidence.

### Fresh recording and save

SEM-526 records a new scene 1-1 run through the unmodified retail menus.
The player moves, takes a photo, and reaches the death result. The replay
is saved through the numbered slot and name-entry screens. Retail and
both reconstructed links then open that same file from Replay Browser.
All 26 gameplay and input fields agree through all 3,179 input indices.
Each reaches the same result (one photo, zero points) and returns to the
browser after confirmation. The two rebuilt links start the separate
stage timer at index 33, compared with 35 in this retail run. The
recording, trace comparison and PE/map hashes are under
`.analysis/pi/result-playback-state/` and
`build/position-independence/result-playback-state/`. In the other
direction, the reversed build saves a second, independently seeded run.
Retail plays all 3,180 indices from that file, reaches the recorded score
and photo count, and returns to the browser.

### Shared storage and reset boundaries

SEM-526 found that all 360 checked ANM manager operands in the 13 normal
clients followed the single slot in `AnmManager.obj`. The old comparison-only
`g_SceneAnmManager` alias is now absent from the exact ledger as well as both
normal maps. In the current links `g_AnmManager` is at `0x004B9FE0` and
`0x004F0248`, respectively.

`ReplayManager::Initialize` copies exactly `0xC8` configuration bytes
between the decoded replay input header at `+0x18` and the active photo task
at `+0x34`.
Playback does not overwrite the adjacent task flags at `+0xFC` or write a
second task. The ten snapshot cases in
`.analysis/pi/result-playback-state/check-replay-snapshot.py` check both
copy directions, load-only, and failed-load behavior against retail and
both links. The later [exact `GetInput` checkpoint](BUILD_MATCHING.md#getinput-canonical-exact-closure)
relinked `Controller.cpp` in both orders. The two new links agreed with retail
in all 1,312 `GetInput` cases, and all 22 relocated operands resolved to their
linked owners in both layouts.

The EnemyInf constructor runs at different addresses in the two links.
It initializes the same `0x26AE30` bytes as retail, preserves canaries on
both sides of the allocation, and leaves the independently relocated
effect-manager pointer untouched. Both this fixture and the ten replay
snapshot cases also pass on the SEM-680 normal links. See
`.analysis/bullet-control-word/{check-enemy-reset,check-replay-snapshot}.log`.

The scene group table moves from `0x004B5488` to `0x004B5550`. All twelve
pointers retain their catalog offsets; the 93 records, including paths
followed to their strings, match retail before runtime initialization. Both
links also agree with retail on five `mission.msg` publications and six
save states covering counts, attempts and unlock progression.

A bounded `PhotoGameTask::Update` fixture in the same pair varies the update
on which the active-menu slot clears. In all three images the loader gate
sets the FPS-reset flag without advancing the timer, the menu gate publishes
transition readiness without advancing it, and the timer advances from the
first ungated update. The fixture substitutes worker shutdown but executes
the linked timer and gate; it checks 325 steps per image. See
`.analysis/bullet-control-word/{check-scene-catalog,check-stage-start}.log`.

## ANM preload and replay startup

SEM-393 separates the synchronous and asynchronous preload names on the
shared ANM manager. Both normal links resolve 18 asynchronous loads, one
synchronous load and two texture creation calls to their moved targets.
A comparison against the preceding pair of
links finds one game code section with different instruction bytes outside
the relocation slots, `AnmManager::ReadAnmEntries`. The other 926 game code
sections and all 639 checked initialized-data operands follow the same
references in both sets of links.

The regular link, the pre-change reversed link and a repeat of the current
reversed link match all ten gameplay fields at all 2,712 indices of
`demo0.rpy`. Each finishes with score 52,930 and six photos. The first run
of the same reversed executable starts the player's entrance one frame
earlier relative to the replay cursor and finishes at 52,760. The stage
timer starts one tick later than retail in all four runs. The two current
reversed runs use byte-identical executables.

The replay callback runs at priority 7 and the player at priority 11.
Both check the gameplay-loading bit at `PhotoGameTask + 0xFC`. A
linked-code fixture clears the bit before, between and after those
callbacks. When it clears between them, the player updates while the
replay cursor stays put. Retail and the pre-change and current links
all permit that ordering, which accounts for a one-frame head start.
The traces and fixture are under
`build/position-independence/anm-preload-owner-demo/` and
`.analysis/pi/anm-preload-owner/check-replay-start.py`.

## Score-file owner and current link layouts

SEM-400 publishes the score owner through `g_ResultSaveData` in both
profiles. In the reversed normal link the slot moves from `0x004D7800`
to `0x004DCC0C`. All 133 code operands follow it, including the stores in
initialization and release and the reads in the photo task, results and
Scene Select. Thirteen lifecycle and writer calls follow their functions.

The new pair of normal PEs resolves 11,496 game code operands and 639
initialized-data operands. All seventeen game dynamic initializers are
registered in both links. A fresh library comparison resolves 7,748 code
references and 1,007 initialized-data references. Both links have the same
172 initial import names or ordinals, with 127 address-table slots moving.

The linked score code writes and reads the same bytes as retail in twelve
round trips, including the embedded profile and its scene selectors. The
fixture supplies file and heap calls and executes the game's actual RNG,
compression, encryption and checksum code. The tests and maps are described
in [SEM-400](SEMANTIC_HISTORY.md#sem-400--share-score-file-io-and-lifetime).

## Active task and demo0 regression

After SEM-407, both normal links play the original archive demo0 under
Wine/Xvfb and release the replay manager at index 2,711. All 2,712 sampled
indices agree with the retail trace on score, player position, RNG seed,
camera state and capture fields. Both games finish with 52,930 points and
six photos. The regular link also matches the stage timers. The reordered
link's stage timers lag by one tick after the first advancement.

The matching normal objects account for 926 code sections, 11,476 code
relocations, 844 initialized sections and 639 initialized-data
relocations in both links. Both register all 17 game initializers and the
CRT cookie initializer. The 172 import identities agree, including 127
address-table entries that moved. See `.analysis/pi/active-task-consumers/`
for the checks and `build/position-independence/active-task-consumers-demo0/`
for the two traces.

## Current EnemyInf link comparison

SEM-430 gives the factory, draw traversal and chain callbacks one
EnemyInf declaration. The factory moves from 0x004195E0 to 0x00442330.
Both photo task builds call the factory and destruction methods through
the same symbols. All twelve checked EnemyInf lifecycle, callback and
ANM references follow their destinations. The retail executable and
both links agree on allocation, callback registration, failure cleanup
and draw traversal in the focused fixture.

The current pair resolves 11,474 game code references and 639 initialized
data references. The library replay resolves 7,748 code references and
1,007 initialized data references, with five zero-relocation COMDAT
sections handled as described above. Both builds import the same 172
names or ordinals across nine DLLs, and 127 IAT entries move. See
`.analysis/pi/enemy-manager-task/`.

## ECL comparison calls and replay

SEM-432 removed a RunEcl-local `CompareOperands` that shared the
canonical function's decorated name. Both link maps now list only the
EclDependencies definition, and the actual call operand reaches it in
both layouts. The 369 operand resolver calls also follow their moved
destinations.

Removing the local helper and its associated sections leaves 11,448
game code references and 639 initialized-data references. The current
library replay resolves 7,748 code references and 1,007 initialized-data
references. All 172 PE import identities still agree, with 127 IAT
entries moving.

The original and both normal links finish the archive's `demo0.rpy`
with 52,930 points and six photos. Score, position, RNG and camera
samples agree at all 2,712 input indices. The stage timer first advances
at index 28 in retail and 29 in both normal links. The integer stage
timer matches or is one tick behind retail throughout. See
`.analysis/pi/ecl-resolver-owner/` for the checks and
`build/position-independence/ecl-resolver-demo0/` for the traces.

SEM-455 links all four ECL world-spawn calls to the same
`AnmLoaded::CreateVmAtWorld`. The factory moves from 0x0040C1E0 to
0x0044F240. The paired game sections resolve 11,446 code relocations
and 639 initialized-data relocations. The library comparison resolves
7,748 code and 1,007 initialized-data relocations. Both layouts agree
with retail on the stored-handle cases and the complete demo0 gameplay
trace. See [SEM-455](SEMANTIC_HISTORY.md#sem-455--share-the-ecl-world-spawn-return-path)
and `.analysis/pi/ecl-spawn-result/`.

SEM-456 publishes one shared handle call path for RunEcl and EclExtended.
The 23 lookup calls and the deferred-delete call follow their canonical
methods in both links. Both layouts complete the three archive replays and
match retail on all ten sampled gameplay fields at all 8,127 indices.
The integer scene timer matches throughout demo1 in both layouts and
demo2 in the reordered layout. The differences in the other runs begin
at the first timer advance and stay within two ticks. See
[SEM-456](SEMANTIC_HISTORY.md#sem-456--share-ecl-anm-lookup-and-deferred-deletion)
and `build/position-independence/ecl-shared-handle-cycle/`.

SEM-458 moves both extended-callback clear-color writes directly onto
Supervisor+0x7B8. The linked field moves from 0x004DB210 to 0x004D58B0.
Both layouts execute the same writes and retain the same color storage
as the other clients that use the initialized reference. The normal
callback object matches all 22 target extents and 181 relocations.
See [SEM-458](SEMANTIC_HISTORY.md#sem-458--share-all-22-extended-ecl-callback-bodies).

SEM-459 gives both builds the same six BulletInf tables. The script-base
table moves from 0x004B7088 to 0x004B8710, and every table matches its
retail bytes in both link orders. Spawn, transform and capture calls use
the canonical ANM and player destinations. The 35 normal BulletManager
units match their target extents and all 268 relocation fields. See
[SEM-459](SEMANTIC_HISTORY.md#sem-459--share-the-bulletmanager-lifecycle-and-motion-code)
and `.analysis/pi/bullet-shared-motion/`.

## ANM VM lifetime and handles

SEM-445 uses AnmManager for insertion, lookup and unlinking, and
AnmLoaded for all three VM creators. In each normal layout, 14
checked references from those paths reach the moved manager slot
and methods. The regular and reversed objects agree with retail on
creation, handle allocation across wraparound, deferred deletion
and unlinking. See [SEM-445](SEMANTIC_HISTORY.md#sem-445--share-the-anm-vm-lifecycle)
and `.analysis/pi/anm-vm-list-owner/`.
