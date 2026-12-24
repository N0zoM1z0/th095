# Runtime issue ledger

> The paired Windows scenarios and artifact hash below are from the 2026-09-10
> production checkpoint. See `RE_HANDOFF.md` for current build and runtime evidence.

This ledger tracks whole-program failures separately from function-level exact
matching. A successful link or exact function comparison does not close a
runtime issue; closure requires a reproduced cause plus a relevant build and
runtime check. Conversely, a runtime repair does not grant exact credit.

Status meanings:

- `closed`: the cause is established and the repaired path was exercised;
- `fixed / confirmation pending`: the evidence-backed repair is built, but the
  exact user-observed interaction still needs a post-fix manual replay;
- `open`: no accepted cause or repair yet.

## Issue index

| ID | Status | User-visible symptom | Established cause / disposition |
| --- | --- | --- | --- |
| RT-001 | closed | Startup could exit before reaching a usable title screen. | The production front-end callback ran before asynchronous title loading cleared bit 0 at `FrontEndController+0x6120` (`titleLoadIncomplete`). `FrontEndController::Update` now breaks the calc chain while the loader thread is active, and the loader clears that bit before publishing itself inactive. Both builds share this path; the production-only guard was removed in [SEM-698](SEMANTIC_HISTORY.md#sem-698--share-the-retail-title-load-dispatch). |
| RT-002 | closed | Mission Select could not enumerate/start the real scenes. | Production lacked backing storage for the 93 scene records, group tables, and unlock/capture tables. The canonical target data is reconstructed. |
| RT-003 | closed | Entering gameplay faulted. | Background/ANM read a null duplicate of target `0x004C4A34`; both now use `g_Supervisor.currentBackgroundViewport @ +0x3C4`. |
| RT-004 | closed | Retry/result transitions could exit. | The runnable link did not consistently publish the live task through `g_Supervisor.photoGameTask @ 0x004C4DF4`, and one attempted repair incorrectly collapsed it with standalone slot `0x004BDEC8`. Production now preserves both target slots and their distinct lifetimes. |
| RT-005 | closed | Gameplay UI and bullets rendered, but the playfield background was black. | Stage scripts updated duplicate camera globals while rendering used Supervisor viewport 0. All background camera/script fields now share that embedded viewport owner. |
| RT-006 | closed | BGM was absent although graphics worked. | SoundPlayer used a legacy Supervisor layout and interpreted unrelated bytes as music disabled/preload enabled. Production accessors now use the TH095 Supervisor layout and configuration offsets. |
| RT-007 | closed | An unattended demo could exit after the player was hit; similar transitions were intermittent. | The startup worker and main thread could postload the same ANM entry concurrently. Production serializes the two consumers through Supervisor critical section 6. Three fresh-prefix demo runs passed all 21 checkpoints, and the gameplay escape/retry scenario passed all five. |
| RT-008 | closed | ESC back to title produced a title background with no six menu labels and a stray Japanese scene-description fragment. | SceneSelect and MusicRoom cleared/wrote `title.anm` entry 0 instead of the shared writable text ANM at `g_Supervisor.textAnm` (`0x004C4AAC`). Result replay-label VMs had the same wrong-owner family. All production consumers now use the embedded text owner; paired original/reconstruction return scenarios render the menu again and remain alive. |
| RT-009 | closed | The title screen's third and fourth entries opened Options and Music Room in the wrong order. | The source cases and private switch-table labels were paired incorrectly. Target row 2 requests state 8 (Music Room), while row 3 requests state 7 (Options). The linked routing and relocation manifest now encode that mapping; paired entry tests open the same screens as the original. |
| RT-010 | closed | Confirming Save Replay, or choosing the keyboard's Finish entry, exited or froze after either scene 1-1 or 1-2. | Target `Lzss::m_Dict` and `g_DecompressionRing` both resolve to `0x004E24A8`, but production allocated two arrays. `CompressData` filled one while the tree matched the other, producing replay payloads that decoded entirely to `0x01`. Production now routes the LZSS tree through the shared ring. A paired pre-fix run froze only the reconstruction after Finish; the identical post-fix run returned both executables to a populated slot list. |

## ANM postload interleaving and failure

An expanded fixture pauses the synchronous loader inside either of two
texture uploads. The retail service duplicates the in-flight upload at
both positions. In both VC7.1 links and Clang Win32, Supervisor lock 6
blocks the service until the loader has finished; each entry is uploaded
once.

A failure injected at either upload makes retail `LoadAnm` read
`NULL + 0x18` at `0x00443050`. The normal path returns NULL and releases
the lock. For asynchronous uploads, `ServicePreloadedAnims` reports the
error; the waiting worker's result depends separately on its exit signal.
Cancellation while parked returns NULL without consuming the pending
entries, which the service can still drain. These are scheduled tests of
the linked code at its texture and critical-section boundaries. Evidence:
`.analysis/retest-load-order/postload-fault-site.log`.

## Replay load publication can split a calc pass

The native rotation at `b2d3ef9` completed demos 0 and 2 with every sampled
retail gameplay field equal and returned to title after each. Demo 1 returned
after only 748 of 2,331 expected frame samples. At replay index zero its player
was already at Y=480 rather than the retail reference's Y=400. The following
positions initially match the reference one player update later; the score
then diverges on the first capture. This run is not a full rotation pass.

`PhotoGameTask::Load @ 0x00417D20` clears `gameplayLoadActive` on the worker.
Replay and player calc callbacks test that same bit separately at priorities
7 and 11. A scheduled test runs the actual loader before, between, and after
the two gates. Retail, both VC7.1 links, and Clang Win32 all execute a player
tick without a replay frame when the loader publishes between the gates.
This accounts for a possible one-tick lead without any change to replay data
or input mapping. The live trace does not capture the worker's publication
instruction itself; it does not identify the exact early-return trigger.

A focused rerun used the identical native ELF and selected demo 1 by
setting only the idle title counters. It observed loading clear at replay
index zero while Y was still 400. All 2,331 samples matched the ten retail
gameplay fields at the same indices, and the scene returned to title with
46,530 points and five photos. The successful run does not remove the
publication window or justify aligning fields by shifting indices.

A later hardware-breakpoint test on the unchanged native ELF reproduced
the early return by scheduling the real worker store after replay and
before PhotoStage in the same calc pass. The first replay frame again
started at Y=480. At index 747, with 10,060 points, `PhotoGameTask::Update`
requested title: the result and death-transition flags were set, the photo
limit flag was clear, and live input was zero. The scene returned to title.
Publishing before the replay gate instead kept Y=400 on the first frame.
At index 2330 the task requested title with 46,530 points and the photo
limit set, not the death flag, and returned to title. The debugger selected
demo 1 through the title counters and controlled thread order; it did not
write the loading flag, replay, or gameplay state.

Evidence: `.analysis/retest-load-order/` (`split-mi2.log`, `coherent-mi2.log`),
`.analysis/th08-readability-audit/` (`native-rotation-final.log`,
`native-rotation-partial-compare.log`, `load-publication-window.log`), and
`.analysis/native-demo1-publication/current-compare.log`.

## Shared text ANM incident

Target `0x004C4AAC` is `g_Supervisor.textAnm`. A hash-attested Ghidra xref
review found thirteen references:

- PhotoCard initialization at `0x004086FC`;
- startup publication/use at `0x004242FE/0x00424303`;
- ResultScreen replay-label initialization at
  `0x00428B1C/0x00428B36/0x00428DC0/0x00428DD9`;
- SceneSelect preview construction at `0x0044861D` and its expanded texture
  clears at `0x0044BF17/0x0044C188/0x0044C3F9`; and
- Music Room text use at `0x004510E1/0x0045134E`.

PhotoCard was already routed correctly. Production SceneSelect, MusicRoom, and
ResultScreen were not. The repair is intentionally one owner family:

- `SceneSelectUpdate.cpp` clears `g_Supervisor.textAnm->textures[0]`;
- `SceneSelectController.cpp` creates scene-description VMs from that owner;
- `MusicRoom.cpp` clears it and creates its eight description VMs from it;
- `ResultScreen.cpp` initializes replay-label VMs 21/22 from it in both replay
  initializer paths.

This was not an error in the accepted state-machine semantics. It was a
runnable-link receiver/owner error: several ANM objects expose the same API, so
a method call can compile, link, and even look structurally plausible while
mutating the wrong texture atlas.

## Switch-table comparison blind spot

`FrontEndController::UpdateMainMenu @ 0x00446A50` demonstrates that a
relocation-normalized object comparison is not sufficient when two private
labels have the same relocation type but different semantic destinations. The
target emits the state-7 block before state 8, but routes menu row 2 to state 8
and row 3 to state 7. The source now preserves both facts, and the adjacent
private-label entries in `config/match-units.toml` name their real targets.

Future switch reviews must verify the linked jump-table destination for each
case, not only masked bytes, mnemonic equality, or relocation counts.

## 2026-09-10 verification checkpoint

The repaired production build is a 780,288-byte PE32 i386 GUI executable with
SHA-256
`8e009628f6e41af753b0eb765877c41b877d9f412b020f1b3607cfdbdcfac97f`.
The front-end five-source batch replayed 37/37 configured exact units; the
compression owner repair replayed all 9/9 Compress/Decompress/Lzss units.

Paired original/reconstruction runtime scenarios passed as follows:

| Scenario | Relevant reconstructed result |
| --- | --- |
| Mission Select -> ESC -> title | Six menu labels restored, stray preview text absent, process alive; returned-title RMSE `0.0183221`. |
| Title row 3 | Music Room opens in both processes; process alive; opened-screen RMSE `0.0328018`. |
| Title row 4 | Options opens in both processes; process alive; opened-screen RMSE `0.0200367`. |
| Music Room -> ESC -> title | Both return to title alive; returned-title RMSE `0.020138`. |
| Options -> ESC -> title | Both return to title alive; returned-title RMSE `0.021678`. |
| Save Replay -> slot 1 -> Finish | Pre-fix reconstruction froze on the game frame while the original returned to the slot list. Post-fix both returned alive to a populated list; final normalized RMSE `0.0476551`. |
| Scene 1 capture -> save replay -> scene 2 | User-observed Windows run of the current artifact completed the transition without an exit. |
| Saved replay playback | User-observed Windows playback completed normally. |
| Scene 2 death -> title | User-observed Windows run returned to the corrected title menu without an exit. |

The test-only `run-no-death-test.bat` launcher provides wider manual scene
coverage without producing another executable. Its PowerShell helper is pinned
to the 2026-09-10 reconstructed build (SHA-256 `8e009628…`) and that build's
`Die` RVA, so it rejects later builds. It verifies both the disk hash and live
prologue, writes one in-process `RET` byte, restores the
original page protection, and reads the byte back. A real Windows launch passed
all of those checks on 2026-09-10; the smoke-test process was then deliberately
terminated. This tool does not patch the canonical target, does not modify the
normal reconstructed executable on disk, and is not a release configuration.

## Replay compression incident

The 777-byte `replay/th95_02.rpy` produced by an earlier reconstructed build
has a structurally consistent 569-byte encrypted stream and advertises 4,526
decompressed bytes. Independent execution of the exact decrypt/LZSS algorithm
consumes the complete stream and emits exactly 4,526 bytes, but every byte is
`0x01`. The resulting header fields claim impossible `0x01010101` input/FPS
stream sizes. Both the canonical executable and the pre-fix reconstruction
stop making progress when `ResultScreen::LoadReplays` scans this file.

The canonical relocation ledger already showed why: exact-facing
`Lzss::m_Dict` and `g_DecompressionRing` both resolve to the same target owner
at `0x004E24A8`. The former production map instead placed them at
`0x004DD4B8` and `0x004D3508`. `CompressData` filled/read the ring while
`Lzss::InitEncoderState`, `AddString`, and the other tree helpers maintained
the separate dictionary. The encoder therefore chose matches against zeroed
data rather than its input.

The initial repair redirected the production tree to the decompression
ring. SEM-518 gives the normal and exact builds the same
`g_LzssDictionary` definition. The encoder, tree and decoder all reach
this array, and the retail relocation destinations agree.

The paired `replay-save-finish` scenario is a direct negative/positive oracle:
before the repair, the original returned from Finish to the slot list while
the reconstruction remained on a frozen gameplay frame. After the repair,
both returned alive and displayed a newly written slot 1 with matching name,
scene, time, and score fields. The post-fix normalized RMSE is `0.0476551`.

Previously generated all-`0x01` replay files are not repairable because their
real input was lost. Quarantine or remove them before testing the fixed build;
otherwise even the canonical loader encounters the old corrupt stream.
