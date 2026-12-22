# VC7.1 build and strict matching

## Proven toolchain

The target uses the Visual C++ .NET 2003 generation. The pinned compiler and
linker report:

```text
Microsoft 32-bit C/C++ Optimizing Compiler Version 13.10.3077
Microsoft Incremental Linker Version 7.10.3077
```

Their binaries, repository commit, and hashes are fixed in
`config/tools.lock.toml`. Exact profiles are proven per unit rather than
assumed for the whole executable.

## Probe compilation

Require flags explicitly so an unverified default cannot become accidental
project truth:

```bash
scripts/compile-probe.sh \
  .analysis/probes/example.cpp \
  build/probes/example.obj \
  /O2 /Ob1 /GX- /GR-
```

The example flags illustrate invocation only. Promote a profile only after
target control flow and repeated compiler experiments support it.

## Whole-program VC7.1 build audit

Function-level comparison does not prove that the reconstructed translation
units form one link-coherent program. Run the independent whole-build graph and
toolchain gates with:

```bash
python3 scripts/build-whole.py --check
python3 scripts/build-whole.py --compile-only
python3 scripts/build-whole.py --link-only
```

The first command is target-independent and verifies that every
`src/**/*.cpp` file appears in `config/match-units.toml`, that each source has
one canonical profile, and that the production object names do not collide.
The compile step attests the locked compiler/linker hashes and version banners,
cold-compiles each unique source under its manifest profile, and verifies i386
COFF output. Running the script without a mode performs both the cold compile
and the link. `--link-only` is the fast iteration path after a successful
compile.

The link uses the verified target's import-library order, PE32/i386 GUI flags,
and `/OPT:NOREF` so an unused COMDAT cannot hide a missing production
dependency. The pinned SDK's `d3dx8.lib` carries an unused `libci.lib` autolink
directive although the pinned tool package does not contain that legacy
iostream library. `/NODEFAULTLIB:libci.lib` suppresses only the library lookup;
any real missing iostream symbol remains unresolved and fails the link.

The initial 2026-09-08 fail-closed audit recorded 515 unique unresolved names.
At a later historical checkpoint, canonical ABI and production-owner repairs
had reduced that to 239 unique names across 258 diagnostics while all 88
objects compiled. Those counts are archaeology, not current state: the
production graph now links with zero unresolved symbols. Always read the
latest build report and [handoff](RE_HANDOFF.md) rather than copying an
intermediate checkpoint forward.

An unresolved symbol is a source/link-coherence failure, not a loss of existing
function-level exact credit. Repair it by moving declarations and definitions into
production-linked translation units, one target-address family at a time, and
replaying every affected exact unit. Do not use duplicate shims, fake globals,
`/FORCE:UNRESOLVED`, or arbitrary linker aliases to manufacture an executable.
As with the earliest TH08 i386 validation, the reusable principle is a complete
compile, complete link, and machine-format attestation. TH095 deliberately uses
the original VC7.1/PE toolchain rather than creating a Linux port.
The closed family-by-family procedure is maintained in
`docs/WHOLE_BUILD_TODO.md`; the later global-owner/Chain review is in
`docs/OWNER_AUDIT.md`.

## Canonical unit requirements

Before adding a unit to `config/match-units.toml`, establish:

- a reviewed target entry and complete accepted extent;
- a durable address/name mapping;
- a natural source implementation and exact VC7.1 compile command;
- the COFF symbol and object that own the emitted body;
- every relocation transformation needed for comparison;
- an input digest or report path that makes the result replayable.

Record exact state only when the complete accepted extent has zero byte
differences. If a compiler-generated jump table, handler, or adjacent tail is
part of the function's accepted unit, encode that extent explicitly rather
than truncating comparison at the convenient symbol size.

`size` is the authored coverage credited to the function inventory.
`compare_size` may extend beyond it when the COFF auxiliary extent owns
compiler-generated tables that must also replay exactly. The comparator never
credits the extra bytes as authored coverage.

For instruction and stack-home analysis, disassemble only the reviewed authored
body.  Do not feed the raw COFF auxiliary extent to Capstone/IDA as if every byte
were executable authored code: unresolved `DIR32` table fields are often zero in
the object and can decode as plausible `add [eax], al` instructions.  Establish
the target body boundary first, then replay the compiler-owned tail separately.
Current examples are `MidiOutput::ProcessMsg` (`0x74A` authored / `0x89E`
compared), `UpdatePhotoCamera` (`0x1C67` authored / `0x1C7B` COFF extent), and
the current `SpawnSingleBullet` source (`0x7E9` authored / `0x80D` COFF extent).

## Comparison tools

`reccmp 0.1.6` supplies mapped project comparison and `objdiff 3.8.0` supplies
interactive COFF comparison. Neither tool makes a claim safe by itself. The
configured target hash, reviewed extent, relocation policy, cold rebuild, and
ledger promotion together form the acceptance gate.

The Main lane uses the TH08-corroborated VC7.1 profile
`/MT /EHsc /Gs /DNDEBUG /Zi /Gy /GF /Oi /Gr /Od /Ob1`. Canonical TH095
configuration, window, timing, and D3D units confirm the source shape,
including inline helpers made observable by `/Ob1`. Switches that leave no
trace in a bounded unit remain reproducibility settings rather than claims
about every original compiler option.

Replay it with:

```bash
python3 scripts/build.py --unit main-render
python3 scripts/compare-coff-function.py --unit main-render --json
```

The canonical comparator verifies the complete 420-byte extent and all 33
explicit COFF relocations. Diagnostic mode can compare another COFF symbol
while excluding relocation fields from a structural score:

```bash
python3 scripts/compare-coff-function.py \
  build/probes/Main.obj SYMBOL 0x00420770 420 --json
```

Canonical replay also compares the payload of floating-point constants and
VC7.1 pooled narrow strings referenced by DIR32 relocations. A string
reference may point inside its pooled object. The comparator uses the COFF
addend to compare the suffix reached by the instruction, including its
terminator. See [SEM-493](SEMANTIC_HISTORY.md#sem-493--verify-and-repair-pooled-diagnostic-strings).

A diagnostic `structural-exact` result is compiler-oracle evidence only. It is
not eligible for `config/matches.csv` until every relocation and a replayable
unit are committed.

VC7.1 may emit an implicit constructor as a typed COMDAT symbol without a
function-definition auxiliary record. In that bounded case the comparator
accepts the reviewed manifest `compare_size` as the extent only after checking
that the symbol is a function, resides in a code section, and fits completely
inside that section. Byte replay and the full relocation manifest remain
unchanged; this rule is used by `anm-vm-base-constructor`.

The large ECL dispatcher is replayed independently from the ANM translation
unit:

```bash
python3 scripts/build.py --unit ecl-manager-run-ecl
python3 scripts/compare-coff-function.py --unit ecl-manager-run-ecl --json
```

The unit credits the 27,091-byte authored body and compares the complete
27,747-byte COFF extent, including 656 bytes of compiler-owned switch tables
and all 647 explicit relocations.

Objdiff 3.8.0 reports `100%` measures for an empty zero-unit project. Treat that
as an empty-denominator UI artifact, never as reconstruction progress. Only the
accepted ledgers drive `docs/PROGRESS.md` and `resources/progress.svg`.

VC7.1 encodes compiler-local `$Lxxxxx` symbol names into COFF relocations for
switch tables. Adding source lines to a shared header can renumber those labels
without changing a single instruction, target destination, or relocation
offset. After any shared-header edit, cold-rebuild every affected object and
refresh only the locally renamed relocation symbols after proving that offset,
type, target, and complete compared bytes remain exact. The 2026-08-30 ANM
preload-service checkpoint cold-rebuilt the current `AnmManager.cpp` and
repaired 168 stale compiler-local identifiers across six switch-owning units;
all fourteen units from that object then replayed exactly. The new service was
kept in an isolated object so it does not immediately renumber those symbols
again. Adding the verified `AnmLoaded::LoadSprite` declaration later produced
a second uniform `+3` identity shift across the same 168 local relocations; a
cold-object audit proved every offset and type unchanged before refreshing the
manifest, after which all fourteen units replayed exactly again.

TH095's game-task runtime provides two further source-shape oracles. A
16-bit input wrapper with an inline `operator&` reproduces the target's
mask-register and truncation flow; treating the same address as a plain
`u16` shortens the code and is not ABI-equivalent. Likewise, the 12-byte
photo counter's inline integer conversion creates the target loop-bound
homes. For large unoptimized frames whose semantics are already proved, a
natural aggregate containing the real locals can preserve their lifetimes
and physical slot order without inert padding. The canonical
`photo-game-task-update` and `photo-game-task-draw-hud` units enforce these
patterns under build 3077.

The exact `anm-load-texture-data` unit provides a second large-frame example.
Its semantic local aggregate contains the real loaded-sprite, offset walker,
raw-sprite pointer, path, D3D surface description, entry pointer, and result;
their member order reproduces the original `0xA4`-byte frame and every target
displacement. The aggregate records the observed four-byte compiler alignment
boundary after the `0x44`-byte loaded sprite without inventing executable
behavior. This source shape replays all 829 bytes and sixteen relocations.

The exact surface-file lane provides a smaller companion oracle. A natural
three-member aggregate ordered as file data, file size, and temporary D3D
surface reproduces `LoadSurface`'s `0x10`-byte frame and its `-0x0C/-0x08/-0x04`
homes. `ReleaseSurface` needs a real local for the deferred-data pointer before
`free`, which accounts for the target's otherwise surprising extra eight
bytes. Keep the secondary-surface, deferred-data, size, and image-info arrays
in the private `AnmSurface.cpp` ABI view: spelling four additional fields in
the shared `AnmManager.hpp` renumbers 168 compiler-local switch symbols even
when every offset, relocation type, and compared byte remains exact.
The same object models capture locals as real aggregates: destination rectangle,
backbuffer, texture surface, and source rectangle for texture capture; destination
rectangle, backbuffer, and source rectangle for surface capture. Their member
order reproduces the target `0x2C` and `0x28` frames without patched
`#pragma var_order` support.

The VM lifecycle lane is a paired positive and negative oracle. A private VM
delete view with an inline destructor naturally reproduces `RemoveVm @
0x00444E00`: VC7.1 emits the target's generated-vertex `_free`, scalar-delete
guard, `operator delete`, and all five local homes for an exact 226-byte body.
A trivial-node delete is 25 bytes short and is not ABI-equivalent. Conversely,
the natural `new AnmVm` source for the three creation entries has the exact
target extents and all 28 relocations. Homes through `EBP-0x3C` agree; only
hidden outer `this` and the final AddVm return temporary need the repeated
`0x14` late phase. A caller-tail `0x14` block reaches the target frame and fixes
those two homes, but incorrectly moves the two early `new AnmVm` EH/allocation
temporaries from target `-0x14/-0x18` to `-0x28/-0x2C`, leaving five comparable
bytes wrong in each creator (`120/125`, `139/144`, `124/129`). A corrected late
AddVm return helper causes build 3077 to eliminate the reservation; moving the
real `new` producer into an inline helper collapses the bodies to 70/88/78
bytes. `AddVm` likewise has exact extent/instruction topology but a two-temp
permutation. Keep these four bodies compiler-observed until a new source phase
separates early allocation from late return; do not add caller-scope storage.

The adjacent frame callbacks are the positive half of the same oracle. Ten
natural `/Od /Ob1` bodies at `0x00444980..0x00444B00` reproduce all 277 bytes
and twenty relocations exactly, including the two viewport callbacks and the
four-counter layer-six reset. The complete `UpdateVms` source naturally emits
356 bytes against the 358-byte target because build 3077 folds one branch in
the PhotoGameTask flag gate. Preserve that semantic source and its exact
dependencies; an explicit no-op jump would encode compiler output rather than
recover authored C++.

Additional stock-VC7.1 local-allocation oracles are now canonical:

- `PhotoEnemy::UpdateScheduledEclCalls @ 0x00416F30` proves that two
  ordinary scalar locals can be fixed solely by the established shallow
  identifier-hash buckets; do not rewrite the dispatch loop when only their
  homes are exchanged.
- Non-trivial vector objects must not be bundled merely to force layout.
  `PhotoStraightLaser::CountNearbyTargets @ 0x0041F280` is exact with
  three independent `Float3` locals mapped through backing identifiers so the
  physical order is `difference -> delta -> local`. An aggregate of those
  `Float3`s makes VC7 emit constructor machinery and is a negative oracle.
- The paired laser `DrawSecondary @ 0x0041F140/0x00420100` functions show that
  moving a real loop-local VM pointer to function scope can truthfully join six
  live locals into one allocation lane. Keeping the original vector expressions
  and mapping `step/count/position/distance/vm/startPosition` through the known
  hash rank reproduces both bodies exactly; rewriting the vectors as an
  aggregate changes codegen even when the storage is semantically equivalent.

The straight-laser collision lane adds a larger var-order/x87 oracle. For
`PhotoStraightLaser::CheckCollision @ 0x0041E9C0`, keep the five long-lived
scan locals outside the inner `hits[256]` scope; mapping them through the
established shallow identifier rank reproduces `sample/minimum/hitCount/
sampleCount/step @ EBP-0x2C..-0x04`, while the inner hit array naturally begins
at `EBP-0x130`. Reuse one real `Float3 maximum` first for half-size and then for
the final maximum. The three live gap scanner integers form one 12-byte
`{gapLength, gapStart, sampleIndex}` semantic aggregate, with no padding. The
collision outside-test is best spelled as an empty outside branch plus `else`;
this makes VC7 build the target short failure trampoline instead of four long
conditionals.

The final x87 fingerprint is target-specific and must not be pushed into the
shared TH08-ancestral `Float3::operator*`. A source-local helper returning
`Float3(scalar * value.x, scalar * value.y, scalar * value.z)` makes build 3077
reuse the integer-to-float conversion as `fild; fst temp; fmul value.z`, then
reload that same temp for Y/X, exactly matching the target. `value.x * scalar`,
explicit float locals, cast-return helpers, assignment-expression locals, and
extra vector intermediates are negative oracles. The fragment packet then writes
the computed gap length to `initialLength` before copying it to `maximumLength`;
the reverse assignment direction leaves exactly three displacement bytes.
`PhotoRotatingLaser::CheckCollision` now closes the same lane exactly for
all 1,767 authored bytes and seventeen relocations.  The former one-byte
"branch-lowering barrier" was a source-CFG error, not an irreducible backend
choice.  After the leading run of captured samples is skipped, the target's
`sampleIndex != 0` arm clears `length` and `gapLength` and jumps into the same
subsequent-gap scanner used by the zero-leading-run arm.  The older probe had
that scanner nested inside `else`, so VC7 quite correctly emitted a near jump to
the function tail.  Keep one `scan_more:` label at the shared scanner and one
common `finish:` return.  In the zero-leading-run arm, put the initial-length
write and `scan_more:` inside the positive `sampleIndex < sampleCount` block;
when the initial zero run consumes the beam, falling out of that positive block
naturally reaches `finish`.  Build 3077 then emits the target's single near
`jge finish` rather than `jl short + jmp near`, while the nonzero arm emits the
target short jump to `scan_more`.  This is a reusable warning: a short/near Jcc
residual can reflect a misplaced shared semantic tail, so compare branch
*destinations* before treating it as mere encoding noise.

- `Background::DrawLowPrio @ 0x00402990` is the positive POD-aggregate case:
  the five real locals form a gapless 0x20 lane
  `{left, top, D3DRECT, right, bottom}`. One semantic aggregate reproduces the
  target without padding.
- `SceneSelectControllerView::RefreshSceneSelection @ 0x0044BBD0` shows that
  local homes and expression evaluation are separate problems. Seven
  dword/pointer locals use the established backing rank, while byte-local
  backing `refreshDisplayStateLocal23` gives `EBP-1`. The remaining one-byte
  body-size difference vanished only when the manual queue write was restored
  as a bounded `__forceinline` helper, which makes VC7 evaluate the LHS
  count/index before the packed RHS and selects the target register chain.
- `LoadSceneSelectionAssets @ 0x0044D0A0` is the large queue-worker companion.
  A reverse-physical-order aggregate of only live fields fixes its shallow
  `queueValue/view/facePath/i/primaryData/primarySize/missionPath/secondaryData/
  secondarySize` lane at `EBP-0x04..-0x220`. For an inlined queue `Front`, pass
  both the queue and destination as pointers so VC7 writes the caller's real
  destination rather than introducing a returned-value copy. For queue pushes
  whose value is already a pointer or scalar local, pass a pointer to that live
  value into the source-local inline helper; a by-value helper introduces a
  non-target argument home. The remaining frame delta partitions into two real
  phase boundaries. Wrap only the sibling `groupPreviewQueue.Size()` expression
  in a four-byte source-local phase; that moves every later compiler temporary by
  exactly one dword while leaving the 0x220 aggregate untouched. Then bind the
  final `g_HelpLoadActive=0 / g_HelpLoadComplete=1` completion notification to
  an eight-byte phase. Placing those eight bytes at thread entry is a negative
  control because it shifts the whole deep lane; the tail phase moves only the
  hidden fastcall/thread home. The result is canonical exact for all 3,070 bytes
  and all 115 relocation destinations.
- `SceneSelectControllerView::Update @ 0x00445E80` demonstrates that an exact
  instruction topology can still differ in extent through register selection.
  A reverse physical-order `0x3C` aggregate fixes the fourteen live surface,
  lock, pixel-loop, interrupt-loop, and paired-VM homes at `EBP-0x04..-0x3C`.
  Put the seventeen common-VM store expressions in a bounded source-local
  `__forceinline` helper so their return-object homes follow call-site order;
  leave the three transition handles and the discarded periodic VM return in
  the outer function. Spell entry mode as a switch, order outer states as
  `0,1,2,3,7,8,9,5,6,4`, and keep a `break` both inside and after each
  game/replay transition block. Build 3077 then emits the exact `0xC0` frame,
  all 714 target mnemonics, all 57 call destinations in order, and the complete
  ten-entry table. The final source-shape key is the three transition-handle
  assignments: `CreateVm` returns a four-byte `SceneAnmVmId`, while the owner
  field uses a representation-compatible `AnmVmId`. Assign the returned wrapper
  as a whole through the typed view. Extracting `.value` first makes VC7.1 load
  `this` before the sret value at all three sites; that rotates later register
  allocation and appears misleadingly as a net one-byte residual across three
  global loads and two `Float3` copies. Whole-object assignment restores all
  2,969 authored bytes, the adjacent 40-byte table, and 101 relocations without
  dummy storage or padding.
- `UpdateMainMenu @ 0x00446A50` needs one fully live 216-byte aggregate for the
  eighteen VM positions, declared in reverse physical order. Its two queue
  drains expose a repeated four-byte semantic phase: leave the real inline
  `Size()` result in the caller, then use one source-local
  `FrontEndDrainQueueValue` helper containing the target-attested storage and
  direct `free(reinterpret_cast<void *>(queue->Pop()))`. VC7.1 then places the
  two queue phases at `EBP-0x144/-0x150` and reproduces the complete 3,299-byte
  body plus 24-byte six-entry switch table. A helper that first names the Pop
  return remains four bytes wrong. The canonical unit therefore compares all
  3,323 bytes and all 68 relocations; table bytes are compiler-owned and are not
  counted as authored.
- ReplayBrowser and HelpMenu add a distinct inline-temporary chronology oracle.
  When a function directly writes `array[index] = CreateVm(...)`, build 3077
  may allocate all anonymous return-object (sret) temporaries in the outer
  function before locals introduced by later inline cursor/timer helpers. If
  the target instead interleaves those sret homes with each call site, move the
  *producing expression itself* into a source-local `static __forceinline`
  helper that performs the store. The sret then belongs to that inline
  expansion and is allocated in call-site chronology; `ReplayBrowser::Update`
  uses this to place six VM-return homes exactly, while `HelpMenu::UpdateHelpMenu`
  also gives dynamic script-index parameters their target homes. A helper that
  merely accepts an already-produced VM id by value is a negative oracle: it
  adds a copy and changes extent. The same rule works for ownership locals:
  `HelpMenuFreeAnmData` contains the real data pointer and `free`, delaying that
  pointer to the case-3 call site rather than inventing storage.
- `ResultScreen::~ResultScreen @ 0x00426880` extends the ownership-helper
  rule to an EH-bearing destructor. Keeping the real help-text pointer and
  `free` inside a source-local `__forceinline` helper allocates that live local
  after the compiler-generated replay-delete homes, reproducing the target
  `EBP-0x18/-0x14` delete lane and `EBP-0x1C` help-buffer home with no dummy
  storage. The same closure exposes an API distinction that private ABI views
  must preserve: `ReleaseAnm(i32) @ 0x00443980` releases an ANM resource slot
  by index, whereas `MarkVmsForDeletion(AnmLoaded*) @ 0x00445270` scans live
  VMs and marks those whose `AnmVm+0x230` owner pointer equals the argument.
  Passing a loaded-ANM pointer through the index API introduces a real extra
  dereference and is semantically wrong even when both calls look like teardown.
- `Background::Create @ 0x004024A0` is a positive control-flow-plus-home
  oracle. The target factory uses an explicit shared failure label after
  `Initialize`, including a null guard around delete; the logically equivalent
  `if/else` source is nine bytes short. Once that authored control flow is
  restored, only the two real pointer homes differ. The established shallow
  backing buckets `background -> averagedPanLocal12` and `chain ->
  restartCommandProcessingLocal05` reproduce them exactly. Declaration order
  alone does not move these homes under build 3077.
- `Supervisor::LoadDat @ 0x00423FB0` proves that the same identifier-hash
  rule applies when one real scalar shares a frame with a large addressed
  buffer. The natural `char versionFileName[128]` is already correct; mapping
  only the real `fileSize` scalar to the established `averagedPanLocal12`
  backing bucket moves it to `EBP-0x04` and the buffer to `EBP-0x88`, closing
  all 151 bytes and fifteen relocations. Do not enlarge the buffer because a
  decompiler reports a 132-byte local: target pseudocode may absorb allocator
  spacing into an array extent. Verify authored array size independently, then
  solve physical homes with a real local rather than inert bytes.
- `PhotoCardInfo::Initialize @ 0x00408670` distinguishes binary layout from
  compiler-visible C++ member semantics. CardInf stores two four-byte POD VM
  handles, not the shared nontrivial `AnmVmId` type: using the latter would add
  member construction to the independently exact CardInf constructor. Dedicated
  inline creators make each zero `Float3` and four-byte VM-return sret belong to
  its call site, producing two consecutive 16-byte allocation blocks. Whole-POD
  assignment then gives the target result-before-LHS evaluation order naturally.
- `PhotoEnemyManager::~PhotoEnemyManager @ 0x004154E0` combines two
  destructor rules. Defining the real empty `PhotoEnemy` destructor in the
  class lets VC7.1 both emit its callable COMDAT for vector destruction and
  inline the direct `spawnTemplate` member cleanup. Separately, an inline ECL
  argument-free helper must take the real enemy and argument index and perform
  the slot load itself. Passing an already-loaded pointer to the helper adds a
  non-target copy; loading it inside the helper moves the one real ownership
  local behind the outer delete-expression homes and reproduces the 480-byte
  target without padding.
- `PhotoPlayer::UpdateMainState @ 0x0042F190` proves the
  complementary allocation-phase rule. Build 3077 allocates anonymous return
  objects owned by the outer function before locals introduced by later inline
  expansions. The target therefore needs the `CreateVm` sret plus six `Float3`
  return objects at `EBP-0x20..-0x68`, even though the focus-zero comparison is
  executed earlier. Keep that real comparison inside a source-local
  `static __forceinline` helper, and keep the real focus-clear assignment in a
  second helper: their value temporaries are allocated after the outer return
  objects, producing the target compare/snapshot/clear homes at
  `-0x6C/-0x70/-0x74` without extra storage. A normal named zero local,
  identifier-hash renaming, changing the equality parameter to `const&`, or
  bundling the three focus values in a semantic aggregate all keep storage in
  the shallow outer phase and are negative oracles. This is the inverse of the
  ReplayBrowser rule above: move the *producer* into a helper to delay an sret;
  move the *scalar consumer/assignment* into a helper when outer srets must stay
  ahead of it.
- `FrontEndControllerView::UpdateMusicRoom @ 0x00450FC0` extends those rules with a
  mixed-phase exact case. Build 3077 can require some `CreateVm` return objects
  to remain outer-function temporaries while fixed VM stores use a source-local
  producer helper; this places the dynamic track/description srets before the
  fixed `0x68/0x69/0x17` srets exactly as the target does. Short-circuit boolean
  allocation is a separate class: an inline helper that directly returns
  `current != previous && current % 2 == 0` makes VC7.1 synthesize compiler
  result homes at the deepest `EBP-0xAC/-0xB0` slots. Spelling a named `result`
  inside the same helper moves those dwords into the middle of the call-site
  lane and is a negative oracle. The parser is the positive POD-aggregate case:
  `{fileSize, trackCount, fileCursor}` is a fully live, gapless 12-byte object,
  not padding. Together with lexical loop scopes, member-handle `GetVm`, a
  call-site ownership helper, and a shared final return, these rules reproduce
  all 2,872 bytes and the complete live `0xB4` frame.

The exact ECL dependency lane adds two reusable VC7.1 source-shape oracles.
First, TH08's eight-scalar `#pragma var_order` in `InterpolateHermite` can be
reproduced without padding by mapping its real locals, shallow to deep, through
`restartCommandProcessingLocal05`, `averagedPanLocal12`, `iLocal11`,
`commandCursorLocal02`, `soundIndexLocal01`, `jLocal00`,
`preloadBufferLocal03`, and the newly verified eighth bucket `bufferLocal04`.
Second, source evaluation surface remains codegen-visible even after local homes
are correct: `CompareOperands` must assign the branch target to the whole
`ZunTimer`, which naturally emits current/subFrame/previous initialization and
places its twelve-entry compiler switch table immediately after the authored
body. Keep table bytes in `compare_size`, never in authored byte credit.

TH095 ECL dependencies also require bounded target-local views rather than
changing the shared TH08-derived `Enemy` ABI. Movement mode/easing/mirror-X use
enemy word `+0x2BF4` bits 10..11/12..14/16, while low-ECL call-stack suppression
uses bit 24 of that same word. `PopEclContext` proves a real `void *argument`
local before `_free`; direct free expression is five bytes short and should not
be replaced by inert storage.

- The exact bullet-photography pair at `0x00407820/0x00408220` proves several
  interacting VC7.1 rules. Small three-float value operators can be ABI-visible:
  `PhotoBulletVector::operator+/-` must take the right operand by `const&` or
  build 3077 emits an extra argument copy before each result. Declaration-time
  initialization and later assignment are also not interchangeable under
  `/Od`; the exact sources default-declare the live vectors, then assign them.
  A real local may be intentionally reused when the target proves the lifetime:
  capture uses `maximum = size/2`, consumes it to form `minimum`, then overwrites
  the same `maximum` with the final upper bound, saving exactly three dword
  homes without fake storage. Finally, x87 unordered comparisons preserve
  lexical form: nearby evaluates Y-squared before X-squared and uses nested
  positive `> radius` rejection, while capture spells the first/third AABB
  rejects as `bulletMaximum < minimum`. Treat these as source semantics, not
  algebraic expressions that may be freely reordered.
- `ClearCapturedBullets @ 0x00407C90` is the exact companion. The shared
  capture source shape is stronger than the earlier packed-frame probe: keep
  `bulletMinimum` and `bulletMaximum` at function scope beside `minimum` and
  reused `maximum`, exactly as the independently exact `CapturePhotoTargets`
  sibling does. Reuse that sibling's calibrated backing identifiers for the
  six shared semantic locals; the additional real capture VM pointer uses the
  `bgmFormatIndexLocal05` bucket behind a readable `captureVm` alias. This
  places all shallow real locals at target homes `minimum -0x0C`,
  `bulletMinimum -0x18`, `bulletMaximum -0x24`, `maximum -0x30`, `bullet -0x34`,
  `index -0x38`, and `captureVm -0x3C`.

  The remaining two dwords are a narrow repeated-target compiler phase, not
  generic padding. `AnmLoaded::InitializeVm @ 0x00404B80` independently has
  shallow homes through `-0x24`, no references at `-0x28/-0x2C`, and hidden
  `this @ -0x30`; Clear has shallow/compiler homes through `-0x110`, no
  references at `-0x114/-0x118`, and hidden `this @ -0x11C`. Bind an eight-byte
  source-local phase only to the real `bullet->Deactivate()` operation. With
  the recovered live-local rank it replays all 1,300 bytes and all 17
  relocations. Moving the same phase to the initial bounds producer gives only
  `551/1232` comparable bytes, while moving it to the `CreateVm/GetVm` expression
  gives `1146/1232`. Do not move the reservation to function scope.

The adjacent task constructor proves that unoptimized VC7.1 preserves nested
member-construction source shape even when the constructor body immediately
clears the complete object. Model the `+0x104` completion state as an enclosing
member containing its `ZunTimer` at `+0x4`, and model the `+0x34` runtime
configuration with an inline constructor that calls `Initialize`; flattening
either member removes the target's temporary pointer home. The canonical
`photo-game-task-constructor` unit enforces all 148 bytes and three relocations.

`PhotoFrontManager::Initialize @ 0x004170F0` is the positive repeated-phase
exception for a large compiler-local reservation. Its target `0x134` frame has
all shallow VM-id/CreateVm homes within `EBP-0x04..-0x28`, then no EBP/ESP
references anywhere in `EBP-0x2C..-0x130` (`0x108` bytes), followed by hidden
`this @ -0x134`. Independently, `PhotoStageDisplayView::Build @ 0x0042C5C0`
repeats the same allocation boundary: shallow semantic homes through `-0x34`, an
unreferenced `EBP-0x38..-0x13C` `0x108`, then hidden `this @ -0x140` and its
deep emission-temporary lane. This satisfies the repeated-target size/boundary
requirement; it is not inferred from a single function's frame size.

For FrontInf, bind the reservation only to a source-local `__forceinline` helper
whose real operation is the first direct `InitializeVm(&vms[0], 4)` after all
CreateVm returns have been materialized. Build 3077 then replays all 521 bytes,
all 421 comparable bytes, and all 25 relocations exactly. The same `0x108`
inside the first CreateVm phase is a 524-byte negative control; early lexical
blocks grow to 539 bytes. Thus the reservation is phase-local compiler storage,
not a generic 264-byte filler. The independent Build target corroborates the
phase boundary but does not by itself license inserting storage into Build; its
source placement must still achieve zero-byte replay.

### Stack frames under VC7.1: name buckets and inline reservations

Two compiler rules explain every local-variable layout and every unreferenced
frame hole recovered so far. Use them before trying any other source shape.
No function groups its locals into a struct to fix their order.

**Locals are placed by name.** VC7.1 build 3077 has no `#pragma var_order`.
Within one scope it hashes each identifier into one of sixteen buckets; a
lower bucket gets the shallower home, and inside a bucket the later
declaration is shallower. Declaration order matters only inside a bucket.
Nested scopes, including the scope of a `for (i32 i = 0; ...)` counter, follow
the enclosing scope's locals in source order. A wrong order therefore means a
different original name or a different scope. Rename the local or declare it
where it is used; do not group locals in a struct or hide the name behind a
macro. `#pragma var_order` lines are kept only as TH08 cross-references.

Arrays follow the same bucket order as scalars. `u8` locals take one byte each
and pack with their neighbours in that order. Retail path buffers are
`char[0x100]`; `MAX_PATH` (260) moves the frame.

To replace a locals struct, list the retail homes from deepest to shallowest
(members of a struct run in that order) and choose names whose buckets never
increase along the list. Declare equal-bucket names in the same order. Read the
retail offsets first: a struct can sit where its members' own names would not.

**Inline functions reserve frame space.** An expanded inline function gets its
receiver, arguments and locals after the caller's named locals, in order of
appearance. A function that is *defined* inline but not expanded still leaves
that space reserved and unreferenced. A frame hole is therefore evidence that
the caller calls a header-inline function:

- A constant argument reserves nothing. `SetColor1Interpolation(60, 0, a, b)`
  leaves eight bytes, one dword each for `a` and `b`.
- The definition must be visible to the compiler, but its position relative
  to the caller did not matter in the `PhotoDistance2D` control.
- Plain `inline` calls draw on a per-function budget; `__forceinline` calls do
  not. Once the budget is spent, earlier call sites lose their reservation.
- The retail address is an independent check. An out-of-line copy of an inline
  function sits in the first using object, not beside its class. For example,
  `SetColor1Interpolation @ 0x00452D70` closes the front-end object and
  `GameErrorContext::Flush @ 0x00421C00` sits with `Main`.
- An implicit constructor behaves like an inline one. Declaring an empty
  constructor changes the reservation.

The holes earlier notes called "allocation phases", with sizes such as `0x2C`,
`0x28`, `0x14` or 8, are these reservations:

| Retail hole | Inline function behind it |
| --- | --- |
| `0x2C` after VM setup, the timer reset, Background stage VMs | `AnmLoaded::InitializeVm`, `InitializeAndSetSprite` |
| `0x28` in the enemy-manager constructor | implicit `PhotoEnemyTimeline` constructor |
| 8 in `Supervisor::StartupThread` | two `ThreadClose` calls |
| 8 in `UpdatePhotoCamera`, 4 in `CountPhotoTargets` | `PhotoDistance2D` |
| two `0x10` holes in `UpdateSceneSelect` | `AnmVm::SetColor1Interpolation` |
| 4 in `WinMain` | `AnmManager::ReleaseSurfaces` |
| 8 in the replay frame step | `ControllerInputSlot::UpdateReplayHistory` |
| the seed copy in replay initialization | `Rng::SetSeed` |
| 8 and 12 in `PhotoEffectManager::Spawn` | laser constructors and `IncrementEffectCount` |

Sections below that attach a storage-only local to an operation record how the
sizes were measured. Their proposed sources are superseded.

Two further effects matter when the two rules do not explain a frame:

- A local of a nested block sits before the inline reservations; a local of an
  expanded inline function sits after the reservations made earlier in the
  caller. `ResultSaveData::WriteBestShotData` needs its buffer size in an inline
  allocation function for this reason.
- A large aggregate such as `BITMAPV4HEADER` is aligned to eight bytes, so a
  four-byte gap beside it is alignment, not a missing local.

### VC7 x87 compare source-shape trap in ECL shot dispatch

For TH095 `0x00412670`, logically equivalent float predicates are not codegen-equivalent under the pinned VC7.1 `/Od /Ob1` profile. The target keeps the accumulated squared-distance value on x87 and compares it directly with `fcomp dword ptr [enemy+0x2C4C]`; several natural rewrites (`distance >= minimum`, negated `<`, nested early return) instead load the RHS and use `fcompp`, changing size/branches. Treat this as a compiler-source-shape problem. Structural proximity is not exact proof, and no asm/padding workaround is acceptable.

The final bounded check also tried direct raw and volatile `f32` lvalues for the minimum-distance field. Build 3077 still emits the same 757-byte load-then-compare sequence, so those type qualifiers are negative oracles too. Do not revisit this lane unless a new source-shape oracle explains the target memory-form x87 compare.

`Enemy::UpdateShotAndAnm @ 0x00413030` is the positive companion. The TH08 member source shape ports directly once only target-local field ownership is corrected: TH095 keeps cadence at `+0x2BC8/+0x2BCC`, direction scripts at `+0x2C0E..+0x2C16`, and selects two ANM banks through runtime `+0x4DF8/+0x4DFC`. Keep `direction` and `AnmLoaded *anm` as the only authored locals. Timer increment and the five script-setup expansions naturally account for the remainder of the target 0x40 frame.

The adjacent EnemyManager task shell adds another reusable rule. Its factory uses the same truthful two-pointer aggregate and shared failure label as the other exact manager factories. `OnUpdate @ 0x00416290` must express the bit-0/bit-2 test and bit-1 test as one short-circuit condition with one return-1 tail. VC7 evaluates helper arguments right-to-left, so spelling them `(bit0, bit2)` reproduces the target load order `bit2 -> bit0`; two separate early-return statements are seven bytes longer.


### Extended-ECL VC7.1 source-shape oracles

The exact extended-ECL callback lane at `0x00413380..0x004149E6` adds two reusable stock-VC7.1 allocation rules. Two real pointer locals can require the opposite declaration order from runtime initialization: entries 12/13/18/19 declare the second Background VM pointer first, then assign the first VM before the second, reproducing target `EBP-0x04/-0x08` without dummy storage. Entry 6 instead uses a gapless 16-byte live aggregate ordered as player pointer, enemy pointer, VM pointer, and squared distance to reproduce `EBP-0x10..-0x04`.

Keep three negative oracles explicit. `Enemy::UpdateMovement @ 0x00412970` reproduces the complete 377-instruction target topology with direct `atan2f`, external exact `Float3::FromAngleMagnitude`, inline vector multiplication, and target-local movement flags at `+0x2BF4`, but the target reserves an unreferenced 12-byte hole at `EBP-0x10..-0x18` matching TH08's unused `Float3 legacyWork`; do not add that inert local. Extended entry 1 at `0x00413410` naturally emits 138 versus 140 target bytes because VC7.1 lowers the `loadedSprite->widthPx` x87 comparison as `test ah,1 / jne` while the target uses `test ah,5 / jp` plus the loop jump; do not insert an artificial branch. The 404-byte effect-spawn callbacks at `0x00413DF0/0x00414090/0x00414290` store the `PhotoEffectManager::Spawn` result into a target local that is never subsequently read; do not introduce a dead result local solely for exact credit.

The second exact extended-ECL batch adds three positive source-shape oracles. Entry 5 proves that a serialized one-byte interpolation mode may originate as a live `i32` local and truncate only at the final byte store; preserving the source width is necessary for the 0x20 frame and branch encodings. Entry 8 proves that a target-observed small-structure return can be represented by a bounded out-parameter view when the compiler writes the sret directly into a real aggregate field; assigning a returned wrapper afterward adds a non-target copy. Entry 20 proves the semantic-aggregate rule at large scale: its 0x48 local aggregate contains fourteen fully live fields and, together with the fastcall homes, fills the complete 0x50 target frame. The camera-mode test must remain a force-inlined boolean helper to reproduce `sete/test`, while the X/Y floating comparisons must preserve their positive `<` source shapes to reproduce VC7.1 unordered branches.

Entries 2, 3, and 4 at `0x004134A0/0x00413620/0x00413750` are additional negative oracles. Each target frame reserves the same completely instruction-unreferenced 0x2C middle region (`EBP-0x10..-0x38` in entries 2/3), despite otherwise recoverable bullet-phase behavior. The three 404-byte effect-spawn callbacks at `0x00413DF0/0x00414090/0x00414290` likewise reserve an instruction-unreferenced 0x2C region in their 0xA8 frames, in addition to storing a Spawn result that is never consumed. Do not add inert storage to promote any of these six callbacks.


Entry 7 proves that one real 12-byte marker vector may be deliberately reused across two semantic phases: first as a movement-angle offset and then as a projected VM position. Stock VC7.1 places the accompanying `firstVm` pointer at `EBP-0x04` from its identifier hash bucket; changing only that real local identifier can move it to `EBP-0x10` without changing declaration order. Prefer a semantic identifier that naturally lands in the target bucket over compiler-jargon aliases when both are exact.
### TH08-to-TH095 subsystem transfer: MIDI positive oracle

The MIDI lane is a high-value example of using TH08 as a source-shape oracle without treating it as proof. Compile the TH08 implementation against the already target-pinned TH095 layout first, then compare each TH095 target function independently. For `MidiDevice`, `MidiTimer`, and the stable `MidiOutput` ownership/playback helpers, build 3077 reproduces twenty-four functions exactly with no source surgery beyond namespace/header adaptation and TH095's target string literal. Four TH095-specific source-shape extensions are now exact, bringing the lane to twenty-eight functions / 5,122 authored bytes. Canonical promotion still requires one relocation manifest per TH095 address; matching a TH08 function or matching object size alone is insufficient. `ProcessMsg` adds an important extent rule: read the first authored `ret`/target boundary separately from the COFF auxiliary symbol size before diagnosing a size mismatch, because VC7 can attach switch tables to the function symbol.

`ParseFile @ 0x00422300` proves that target-local inlining and patched var-order can interact. TH095 has no standalone `Ntohl` body after ParseFile; both 32-bit length reads inline the four-byte swap, expanding the direct TH08 port from 503 to the exact 547-byte target and naturally creating the target `0x38` frame. The eight TH08-documented parser locals are represented as one 0x24 source-order record to reproduce their physical order. One field, the initial `fileData` snapshot, is store-only; retain it only because both the TH08 source and the TH095 target independently contain the assignment. This is a provenance-backed original dead local, not permission to invent dead result locals or inert fields elsewhere.

The exact ASCII draw pair sharpens that rule for declarations with no machine-level use at all. `DrawStrings @ 0x00401700` and `DrawGuiStrings @ 0x00401920` may retain the direct TH08 ancestor's unused `Float3 vector` because four independent conditions hold: the declaration is explicit in the same-function ancestor, its type and 12-byte size agree, the TH095 target has exactly one matching deep compiler home after the five live locals, and full relocation replay reaches 536/536 and 577/577 bytes. Treat this as a strict provenance whitelist, not a frame-size heuristic. An ancestral unused declaration that fails the target/codegen test remains forbidden: adding TH08's unused `u32 padding` to TH095 `TextRenderBufferView::TryAllocateBuffer @ 0x0041BF90` leaves the stock build at 478/490 bytes and receives no credit. The exact closure instead uses only live values: group `{originalBitmapObj, deviceContext, imageWidthInBytes}` into one fully live 12-byte aggregate backed by `averagedPanLocal12`, keep the real `0x6C` `TextBitmapInfo` between the groups, and group `{bitmapData, bitmapObj, formatInfo}` into a second fully live 12-byte aggregate. TH08's patched `var_order` supplies the ordering oracle, but its unused `padding` is still excluded. Every aggregate field participates in real GDI allocation/publication code. Stock build 3077 then produces target homes `-04/-08/-0C`, bitmap-info `-80..-14`, deep scalars `-84/-88/-8C`, hidden `this @ -90`, all 490 bytes, and all five relocations exactly.

`OnTimerElapsed @ 0x00422800`, `ProcessMsg @ 0x00422A70`, and `FadeOutSetVolume @ 0x00423310` are the local-allocation companions. The timer body is already exact-sized; moving only the real `trackLoaded` BOOL into the established `bgmFormatIndexLocal05` identifier bucket gives the target `0x20` frame and also moves VC7's signed-extended 64-bit event-tick comparison temporary to `EBP-0x20/-0x1C`. Fade uses a fully live five-field aggregate ordered deep-to-shallow as clamped volume, status byte, volume byte, channel index, and controller number. ProcessMsg must first separate its 1,866-byte authored body from the COFF-owned `0x154` switch tables. Restore the TH08-proven `beatsPerMinute` and `nextEventDeltaTicks`, use TH095 target-observed direct `malloc/free` plus real allocation/free-owner snapshots, then pack the seven naturally adjacent mixed-size values into one fully live 16-byte aggregate. Calibrated identifier buckets solve the remaining scalar hash cycle; the decisive final step is a bucket exchange between `loopCheckpointTrack` and `beatsPerMinute`, not another dummy local. The resulting stock-VC7 body is 520/520 mnemonics and 221/221 EBP operands with no `var_order` pragma, padding, or assembly.

### TH08 transfer oracle: LZSS helpers, RNG, and TH095 lexical deltas

Use TH08 stable helper clusters as a candidate generator, not as exact proof. Seven LZSS tree helpers and four RNG methods are canonical exact under build 3077 once compiled against TH095 declarations. Their success also proves that `Lzss::m_Dict` and the previously named decompression ring are two source views of target storage `0x004E24A8`; do not create separate target-address claims merely because the source names differ.

Two nearby differences are source semantics, not compiler noise. `AddNormalizeAngle` keeps the TH08 algorithm but changes both escape guards from 16 to 32 iterations. `ZunTimer::Add` must be spelled with the direct path first (`if (g_AnmGameSpeed > 0.99f) subFrame += value; else ...`) to reproduce the target block order.

`DecompressData @ 0x00456220` is the positive patched-`var_order` oracle. Do not simplify away TH08's discarded input checksum: TH095 accumulates every fetched compressed byte and uses the same fetch/checksum macro while draining trailing bits. Once that semantic work is restored, the body is exactly 852 bytes. Stock VC7.1 can reproduce the original local order with established identifier buckets; declaration order still matters for the two real scalar homes `size` and `matchLength`, whose declarations must be reversed to obtain target `EBP-0x20/-0x24`.

`CompressData @ 0x00455E10` is now the exact encoder companion. The TH08 algorithm already gives the exact 1,035-byte extent and all 315 target mnemonics. A target-proven byte bucket closes `outBitMask @ EBP-0x19`, and the established backing/declaration rules place every long-lived scalar except the final pair. The decisive source shape is lifetime, not another identifier: keep `dictHead` in the outer function at `EBP-0x34`, then put the one real `bitfieldMask` declaration and the complete token-writing phase (main encode loop plus final terminator) inside a single nested lexical block. Stock VC7.1 then allocates `bitfieldMask @ EBP-0x38` and replays all 1,003 non-relocation bytes exactly. Four separate per-pack block locals grow the frame to `0x4C`, while swapping only the two backing identifiers leaves the original permutation unchanged; both are negative oracles. `Lzss::AddString @ 0x00456650` remains the aggregate companion: one fully-live 20-byte `{delta, matchLength, testNode, child, i}` object closes all 280 bytes and nine relocations. Neither encoder closure uses inert storage or assembly.

### PBG lifecycle oracle: inline empty virtual bases

An empty base constructor/destructor can be source-significant even when it has no user-visible statements. TH095 `IPbgFile` defines its empty constructor and virtual destructor in the class body. Under VC7.1 `/Od /Ob1`, `CPbgFile` then publishes the base and derived vtables directly in its constructor and teardown path, while the virtual destructor still receives an out-of-line COMDAT copy for the vtable. Keeping the TH08-style empty base functions out-of-line instead emits calls and leaves both derived functions one byte short. Prefer the real class-body lifetime shape; do not replace the gap with NOPs or dummy locals.

The same PBG transfer demonstrates safe semantic deltas. `PbgArchive::CopyFileName` switches from TH08 `MemAlloc` (`GlobalAlloc`) to TH095 CRT `malloc`, while preserving all strlen/strcpy compiler topology. `PbgArchive::Load` additionally reopens the parsed archive with mode zero before returning success. In `Release`, keep filename logging and freeing inside one lexical null guard, and put the true free argument in a source-local `__forceinline` helper: that places its parameter home at `EBP-0x14` after VC7's array-delete and virtual-delete homes. A function-scope pointer steals `EBP-0x04` and rotates every delete-expression home. `PbgArchiveEntry::~` likewise uses conditional CRT `free`, not TH08 `MemFree`.

The encrypted archive read path is now a positive TH095-specific oracle. `ReadDecompressEntry` must spell the buffer choice as the negative structured condition `compressedSize != decompressedSize || outBuffer == NULL`; the positive `&&` form puts the output-buffer block before allocation. The one-byte decrypt-profile local uses the verified `profileIndexLocal08` bucket at `EBP-0x0D`, which frees `EBP-0x04` for the entry pointer and restores the entire inherited TH08 var-order. Keep `% 8`, not `& 7`: stock `/Od` intentionally emits the signed-remainder sequence after zero-extending the byte checksum.

`ParseHeader` is the aggregate companion. The target's authored local region is exactly one fully live 0x20 record laid out as compressed-table buffer, table offset, reused size scalar, 16-byte THA1 header, and decompressed-table buffer. Modeling those fields separately rotates every stack slot; the semantic aggregate reproduces the target and naturally leaves VC7's delete-expression homes deeper in the frame. Update shared `PbgArchiveHeader` to the target 0x10 layout; do not retain the TH08 0x0C shape as a fake compatibility type.

`CPbgFile::ReadWholeFile @ 0x00455BF0` is now a positive local-order oracle. TH095 removes TH08's redundant post-malloc null guard/null-store and directly frees on read failure. The three live values form `{oldLocation, dataLen, data}`; separate scalars are exact-sized but swap data/dataLen homes. `CPbgFile::Open` and `PbgArchive::AllocEntries` are now canonical exact. `AllocEntries` first reaches the exact 524-byte cleanup topology by preserving TH08 `DeleteArray(buffer)` as a null guard, `delete[]`, and post-delete null reset. Its live `{buffer,i,entryData}` aggregate remains outer-function storage, while TH08 `SeekPastString(&entryData)` is restored as a bounded source-local `__forceinline` helper; the real `filenameSize` scalar then belongs to the later inline allocation phase at target `EBP-0x30`, rotating the surrounding new[]/delete[] homes into place without inert storage.

### File/log source-shape oracles: inline lock id and live aggregates

For the file primitives, do not bake critical-section lane 2 into the helper body. The target source passes `id` into a force-inlined helper; under `/Od /Ob1` VC7.1 preserves `mov id` plus `imul id, 0x18` before the Win32 critical-section call. Writing `2 * 0x18` directly is constant-folded early and leaves open/write/close bodies 10–23 bytes short. The same source family also pins failed-open `FormatMessageA` to flags `0x1300` and language `0x400`.

When every target stack slot is live but identifier hashing permutes locals, use a semantic aggregate instead of dummy storage. `ReplayFile::Read` needs `{data, bytesRead}` for `EBP-0x08/-0x04`; `FileSystem::WriteDataToFile` needs `{errorMessage, handle, bytesWritten}` for `EBP-0x0C/-0x08/-0x04`. `GameErrorContext::Log/Fatal` are the complementary positive oracle for compiler intrinsics: ordinary `strlen`/`strcpy` under `/Oi` naturally produce the target inline scan/copy loops, including their compiler-owned temporary homes.

### PhotoInf lifetime and replay-input source-shape oracles

The target constructs each `0x2214` photograph slot from offset `+0x44` as
two six-`AnmVm` arrays. The former nested display object introduced a
separate constructor and destructor call in the normal build. Since
[SEM-379](SEMANTIC_HISTORY.md#sem-379--share-the-photoinf-lifecycle-and-draw-body),
the shared `PhotoStageSlot` declares its two arrays directly and owns the
recorded constructor, destructor and Build.

Second, logically equivalent cleanup control flow is codegen-visible under the
pinned `/Od /Ob1` profile. `PhotoStage::Create @ 0x0042ABC0` needs
`if (Initialize() != 0) goto create_error;`: VC7.1 then keeps the target
conditional jump followed by the two-byte jump to shared cleanup. A structured
success-only `if` is two bytes short. The factory's `{manager, chain}` aggregate
and `Destroy`'s real safe-delete pointer are fully live semantic storage; they
reproduce the target delete-expression homes without dummy locals.

Third, small live aggregates can use natural ABI alignment to recover a target
local order. `ReplayInputSource::Update @ 0x004353B0` uses
`{u16 currentBits; i32 bitIndex}`: the compiler-required alignment places the
fields at `EBP-0x08/-0x04` and closes all fourteen displacement differences.
Do not replace that alignment with explicit padding. Likewise, the exact result
help parser must keep CR/LF tests as signed `i8` comparisons and Shift-JIS
lead-byte range tests as unsigned `u8` comparisons.

`PhotoStage::Draw @ 0x0042C220` is now a positive no-hoist oracle. The target keeps six scalar locals and repeatedly materializes the full slot/VM indexed address independently in each color branch and once more for `Draw()`. Hoisting an `AnmVm*` creates a seventh local and shrinks the exact 434-byte target shape to 370 bytes. Keep the repeated indexed expressions. `PhotoRuntimeView::CountPhotoTargets @ 0x004168D0` is now the positive vector-lifetime companion: a gapless 0x3C aggregate owns `{i, enemy, captureMaximum, enemyMaximum, enemyMinimum, captureMinimum, count}` from deep to shallow; the TH08 `Float3::operator/` body is force-inlined at all three half-size sites; and the final capture maximum must be written as `captureMaximum = captureMaximum + *position`, not `+=`. The non-compound form preserves two anonymous 12-byte Float3 return/copy objects, expanding the all-live frame from 0xEC to the target 0x104 without padding.

### Options initial-VM temporary chronology

`FrontEndControllerView::UpdateOptionsMenu @ 0x0044E4B0` is a large positive oracle for call-site
temporary allocation under `/Od /Ob1`. The exact source puts the complete
`sceneAnm->CreateVm(scriptIndex, 7)` producer in a translation-unit-local
`__forceinline` helper and calls it at both the fixed initial-VM sites and the
loop site. The loop passes the real `initialIndex + 0x6B` expression as the
helper parameter. This preserves the target frame chronology: inline timer and
cursor `this` homes at `EBP-0x2C/-0x30`, four small-struct-return homes at
`EBP-0x34..-0x40`, and the loop script-index home at `EBP-0x44`.

The nearby negative probes are equally useful. Direct call-site producers
front-load the sret homes ahead of earlier scalar source locals. Giving the
helper a named script-index temporary swaps the last sret/index homes and
leaves four displacement-byte differences. A nested return helper grows the
body, and mutating a by-value helper parameter also changes the lowering. Keep
the source-local producer and real parameter expression; do not emulate the
target chronology with inert locals or assembly. The canonical unit covers all
10,103 authored bytes and 372 relocations.

### Score-file load and shared-runtime source-shape oracles

`ResultSaveDataView::ParseScoreFile @ 0x004356D0` is the positive companion to
the score writer. Its target frame has no compiler-only gap: one 24-byte semantic
record contains, from deep to shallow, decompressed allocation size, header
allocation size, the true raw-file free argument, decompressed cursor, remaining
record bytes, and compressed input pointer. Modeling only a subset as an
aggregate perturbs the allocation phase; the complete all-live record reproduces
`EBP-0x18..-0x04` exactly. Keep the reset block as the physical fallthrough of
`if (fileHeader == NULL)`, with parse work in the `else`; this emits the target's
single near `jne` instead of `je short + jmp`.

The two fixed-size record copies are target-visible C++ ownership, not generic
`memcpy` calls. Whole-POD assignment of the 0x60-byte `SC` record and the
0x458-byte raw `ST` profile makes VC7 load the RHS cursor into ESI before
materializing EDI, exactly matching the target `rep movsd` chronology. Plain
`memcpy` computes the destination first and leaves 36 comparable-byte residuals;
a force-inlined copy wrapper is six bytes longer and is also a negative oracle.
The target deliberately allocates `uncompressedSize * 4` bytes before calling
`DecompressData` with the unscaled output size; preserve that observable behavior.

The adjacent runtime math adds two source-level cross-version facts.
`NormalizeAngle @ 0x0041B580` is the single-argument sibling of exact
`AddNormalizeAngle` and keeps the same 32-iteration protection.
`Rotate @ 0x0041B600` differs materially from TH08: TH095 evaluates `sin(angle)`
and `cos(angle)` once each and reuses two live locals, rather than spelling four
CRT calls. Declare `cosine` before `sine`, then execute the assignments in the
order `sine = sin(angle); cosine = cos(angle);`; this reproduces the target
local slots. `GameErrorContext::Flush @ 0x00421C00` is another ownership oracle:
the source body previously written inline in `Global.hpp` corresponds to a real
out-of-line target function, so move the body to `GameErrorContext.cpp` rather
than manufacturing a call-site wrapper or function-pointer scaffold.

`AnmManagerUpdateView::UpdateVms @ 0x00444B10` closes another one-byte
commutative-OR residual without changing load order. Keep the target-positive
PhotoGameTask gate, then call a force-inlined two-argument helper as
`AnmUpdateEitherFlag(flag0, drawVms)`. VC7 evaluates arguments right-to-left, so
bit2 (`drawVms`) is still loaded first and bit0 second; the helper
accumulates `first | second` into the second-loaded register, producing target
`or edx,eax`. Swapping the source operands changes the preceding load/register
chronology and is not equivalent for exact reconstruction.

The score-data constructor/destructor around the parser remain negative oracles.
The constructor target owns one completely instruction-unreferenced four-byte
frame slot; the destructor owns eight such bytes while otherwise performing the
true `+0x00/+0x04` frees and 120 best-shot record cleanups. Do not add inert
storage merely to claim those lifecycle bodies.

### ScreenEffect x87 ordering and VC7 local-label manifest stability

The exact ScreenEffect lane exposes two distinct levels of source sensitivity.
Within the ScreenEffect translation unit, `CalcFadeIn` must spell the multiply
as `timer * 255.0f`; the commuted `255.0f * timer` expression is semantically
identical but reverses the target x87 load chronology. The initial match used
force-inlined ScreenEffectTimer helpers. SEM-350's pinned controls prove that
canonical `ZunTimer`, including its ordinary header-defined constructor and
operators, preserves all fourteen bodies and the factory's member-construction
phase. ScreenEffect now shares that owner and one source body; the earlier
custom timer and blanket prohibition on shared header definitions are retired.
Changes to compiler-private label numbers alone do not prove an emission
boundary.

A unified declaration-only `ScreenEffect` type still changed only the numeric
names of twenty-five `$Lxxxxx`/`$failure$xxxxx` relocations owned by the existing
`Supervisor::UpdateSceneState` switch tables. A byte audit proved zero non-
relocation differences across its complete 1,026-byte compare extent, and every
relocation offset/type/target destination remained identical. Refreshing those
compiler-private object-symbol names is therefore manifest maintenance, not a
source or target relaxation. Never update a local-label symbol unless the target
destination and all non-relocation bytes are independently unchanged.

The expanded ScreenEffect lane adds three reusable VC7 source-shape rules. First,
do not flatten `timer = 0` into three member stores when the target owns the
assignment expression: the inline assignment creates the target temporary phase
used by `CalcArcadePulse`. Second, target photography gates keep the outer
`if (state != NULL) { ... } else { return; }` nesting even when two sequential
early returns are logically equivalent; flattening it removes a short jump.
Third, a one-byte commutative-OR register residual can sometimes be solved
without operand swapping. A force-inlined `EitherFlag(first, second)` called as
`EitherFlag(flag0, flag2)` makes VC7 evaluate flag2 then flag0 (right-to-left
argument evaluation) while the helper accumulates `first | second` into EAX.
This exactly reproduces `or eax, ecx` in both shake callbacks and is a useful
oracle for other one-byte bitfield-OR residuals. The same pattern is now
independently canonical in `AsciiManager::OnUpdate @ 0x00401000`,
`PhotoBulletManager::OnUpdate @ 0x004059C0`, and
`PhotoPlayer::OnUpdate @ 0x00430180`, so prefer it over swapping source
operands whenever the target load order is already proven. Do not generalize it
unless the load order and target accumulator are independently proven.

The former `g_ScreenEffectShakeX/Y @ 0x004C493C/0x004C4940` identities are
PLAYFIELD `screenShakeOffset` components at Supervisor `+0x2CC/+0x2D0`.
ScreenEffect and the layer-six reset now use those real fields in both
products; no independent shake globals or padded parent views remain in these
clients. Applied ANM `+0x20/+0x24` is a separate `Float2`, copied by the viewport
application and independently cleared before layer six. The related storage and
ordering contract is recorded in `SCREEN_EFFECT_SHAKE.md`.

ScreenEffect also provides a strong translation-unit partition oracle. The
portable `DrawSquare` source is semantically and instruction-topology complete in
the main ScreenEffect TU, but build 3077 in that crowded TU folds the six inline
ANM cache clears straight into field stores, removing six `this` homes and
shrinking the body from 887 to 815 bytes. The same ordinary C++ in an isolated
bounded TU preserves one live parameter home per inline clear and matches the
target exactly. Prefer truthful TU isolation when source ownership/compiler
allocation phase is independently evidenced; do not replace the missing homes
with six dummy locals.

SEM-351 confirms that this isolation does not require the old partial ANM or
Supervisor declarations. The normal full-owner source, shared Float3 and a
proper XYZRHW/diffuse packet reproduce all 887 bytes and thirty references in
both products. The separate exact file is retired. A scalar-flat assignment
control emits 624 bytes; keep the genuine vector-construction/copy phases
rather than manufacturing their stack cost. The equally sized ANM XYZ/TEX1
carrier is a different wire contract, not a substitute selected by stride.

For switch-owning functions, compare compiler tables but never credit them as
authored code. `ScreenEffect::RegisterChain` is 598 authored bytes and owns the
32-byte table immediately following it, so its canonical unit uses
`compare_size=630`. Relocation review is mandatory even when every comparable
non-relocation byte matches: the initial TH08 enum port reproduced all such bytes
but sent switch cases 3/4 to the wrong callback targets. The canonical TH095
factory sends value 3 to arcade pulse and value 4 to full fade-out. Its actual
switch-table destinations, not adjacent-game enum names, establish this domain.

### Pre-body member construction as authored source ownership

Two newly exact lifecycle functions show why a short constructor body cannot be compared in isolation from automatic member construction. `Background::Background @ 0x004020C0` has a 389-byte target although its explicit body is only log/reset/timer/singleton work. The target first constructs one timer at `+0x10`, two arrays of four timers at `+0x20/+0x50`, then 8 and 3 `AnmVm` arrays at `+0xF8/+0x1780`; the latter naturally lower through VC7's vector-constructor iterator. Keep this ownership in isolated `BackgroundLifecycle.cpp` rather than adding fake locals to the storage-view TU. The timer constructor store order is `current -> previous -> subFrame`, while the post-memset `Initialize` call is `current -> subFrame -> previous`; both orders are target-visible.

The matching Background destructor is the inverse ownership oracle. Do not hand-write the three-photo/eight-stage VM destructor loops: ordinary C++ member destruction emits the two target vector-destructor iterators. Three real free arguments pass through `__forceinline FreeBackgroundOwned(void*)`, producing call-site homes at `EBP-0x10/-0x14/-0x18` while `this` stays at `-0x1C`. The reload branch direction is also target-visible.

### Photo-score bitfield and contiguous-local oracle

`PhotoCameraState::CalculatePhotoScore @ 0x00433140` demonstrates that a
target read/modify/write sequence can encode an original native-bitfield
assignment rather than a hand-written mask/or expression. With the exact same
642 mnemonics, spelling score bits 0 and 3 as mask/or expressions rotated VC7.1
register allocation and produced a 2,222-byte body. Direct assignments through
the camera and score bitfield views restore the target accumulator chronology
and the exact 2,219-byte body. Prefer this source shape only when the target
shows the complete `and mask -> or assigned-bit -> store` sequence and the bit
positions are independently established.

The same function also proves a legitimate way to recover a dense debug-build
frame without inert storage: one fully-live scoring aggregate owns the two loop
indices, two multiplier inputs, preserved count, list head, bullet score, seven
color counters, presence count, and total score. A separate fully-live bounds
aggregate owns the player/viewfinder pointers and half extents. Their declared
order reproduces the target `0x78` frame and every EBP-relative home. Do not
generalize the aggregate merely from frame size; every member here is read by
the target scoring/control-flow pipeline.


`Supervisor::Supervisor/~Supervisor @ 0x00426350/0x00426450` is the same pattern at a larger ownership boundary. Construction calls `GameConfiguration::Initialize @ +0x11C`, walks two empty `0xF0` viewport members, constructs a timer at `+0x3F4`, and constructs worker members at `+0x648/+0x7A0` before the TH08-ancestral `memset(0x7BC)` plus separate flag sets `0x40` and `0x100`. Both worker ctor relocations resolve to `0x00454E50`, which is byte-identical to the canonical `PbgArchive::PbgArchive` four-dword-zeroing body. Treat that as an ICF/linker-folded alias, not a second function to credit.

The exact straight-laser target counter adds a sibling-reuse rule. `CountPhotoTargets @ 0x0041E750` closes immediately when it reuses the exact `CheckCollision` shallow local rank and vector lifetime: keep `step/sampleCount/hitCount/minimum/sample` shallow, reuse the inner half-size vector as maximum after minimum materialization, initialize `step.z` before `FromAngleMagnitude`, and keep the distance scalar in the inner scope. A broad aggregate or the cleaner semantic ordering shortens the body by 139 bytes.

The adjacent ScoreData lifecycle is now canonical exact; the earlier defer
is superseded. `ResultSaveDataLifecycleView::ResultSaveDataLifecycleView @
0x004354B0` is a 69-byte body whose only nonsemantic compiler interval belongs
to the real `OpenFile("scoreth095.dat", &fileSize, TRUE)` producer.  Keep the
four-byte phase and the live `fileSize` output in one eight-byte operation-local
record; 0/4/8-byte producer controls score 46/53, 52/53, and 45/53 comparable
bytes, while the record gives 53/53 plus all four relocations.  The destructor
at `0x00435580` first restores the two target-observed free-argument snapshots,
which brings the natural 97-byte source to the exact 109-byte extent.  Each of
the two real owned-buffer frees then owns one four-byte source-local cleanup
phase.  Either one-sided placement remains 90/97 comparable bytes; using both
gives 97/97 and all three relocations.  This is an ownership/publication rule,
not permission to add function-scope padding.

### Manager snapshots versus ancestral unused locals

`Background::UpdateStageObjectVms @ 0x00402E90` corrects a misleading ancestry
inference. TH08 declares an unused `unusedQuad`, but the TH095 target actually
references the disputed dword: immediately before `ExecuteScript` it loads
`g_AnmManager` into a loop-local `AnmManager *` home and then reloads the VM as
the call receiver. Preserve that real manager snapshot and use the five
independently target-proven live-local identifier buckets; VC7.1 then emits all
208 target bytes and both relocations exactly. When a frame slot is disputed,
an instruction reference outranks a sibling game's `#pragma var_order` name.

`PhotoEnemyManager::OnUpdate @ 0x00415970` is now canonical exact for all
1,853 authored bytes. Typed `AnmVmId` null/reset operations, overloaded
`ZunTimer` comparisons, and the target-sensitive attached-VM smoothing spelling
`(screen - attached) * 0.07f + attached` first restore every real shallow home
through `EBP-0x70` and all 448 target mnemonics. The final target allocation
frontier is the completely unreferenced `0x20` interval at `-0x74..-0x90`,
immediately before the first attached-VM truthiness temporary.

Do not attribute that interval to one movement call.  Four bounded placements
inside the real movement frontier -- on `IntegrateMovement`, on `ClampPosition`,
immediately before Clamp, or around the pair -- are byte-identical structural
zero-difference controls because they create the same VC7.1 allocation class.
The accepted source therefore names the semantic owner honestly as one
`PhotoEnemyMovementPhase(enemy)` containing the two TH095 movement operations.
The phase size is target-strict: `0x20` gives 1,697/1,697 comparable bytes, while
`0x1C` and `0x24` each fall to 1,637/1,697.  TH08's original exact source and a
rebuild with its patched MSVC7.0 compiler independently show the ancestral enemy
update keeping Clamp/Integrate/Clamp as one contiguous movement block before
post-movement position work.  That ancestry supports the movement-frontier
ownership without pretending TH08 itself has a matching `0x20` gap.  The final
canonical unit replays all 39 relocations; all twenty pre-existing
`EnemyManagerUpdate.obj` units remain exact after refreshing only two
compiler-private timeline `$L` names whose solved destinations are unchanged.


Keep the enemy's three embedded VM-id fields as four-byte POD storage. Making
them non-trivial `AnmVmId` members adds constructor calls and expands the
already-exact `PhotoEnemy` constructor from 641 to 703 bytes. Likewise, do
not add otherwise-unused inline operations to the shared `AnmVmId.hpp`: VC7.1
renumbers internal `$Lxxxxx` COFF symbols in unrelated translation units even
when their machine bytes are unchanged, invalidating reproducible relocation
manifests. Source-local force-inline typed views preserve both the target
object lifetime and stable symbol provenance.


### PhotoItem vector-lifetime and shared-tail oracle

`PhotoItemManager::Update @ 0x0041CE60` is exact only when the source preserves genuine vector lifetime. Reuse the exact `CheckBulletCollision` sibling shape: two real `Float3` bounds plus `{index, item, direction}` form one fully-live 44-byte aggregate; their unused z fields are not padding. Spell launch easing through `(f32)timer`, use scalar-first `ScaleItemVector(f32, const Float3&)`, keep `NormalizeAndScaleItemVelocity(direction, velocity, acceleration)` in that parameter order so VC7 right-to-left evaluation restores the acceleration and velocity-pointer homes, retain source-local indexed/fixed camera-charge helpers, and route timer<4 through the single shared `tick:` tail.

`PhotoItemManager::Spawn @ 0x0041D460` adds three separate stock-VC7 oracles. First, keep the scan body inside the positive `if (index < 150)` arm with `finished:` as natural fallthrough. The semantically equivalent `if (index >= 150) goto finished` form emits `jl short + jmp near` and is one byte longer; the positive arm emits the target single near `jge`. Second, group the real scan index and item pointer as `{index, item}`. VC7.1 then places `item/index` at retail `EBP-0x04/-0x08` while leaving the timer receiver at `-0x0C`. Two ordinary locals with readable names swapped the homes; the aggregate replaces the historical `averagedPanLocal12` macro. Finally, the target repeats the exact laser/AdvanceTransformProgram `0x2C` shallow-to-hidden-`this` boundary: no EBP/ESP reference exists at `-0x10..-0x38`, then hidden `this` is `-0x3C`. Bind that reservation to one source-local helper containing the real late VM setup (`InitializeVm` plus color publication). This replays all 278 bytes and eight relocations. Putting the same phase on `item->timer = 0` leaves four comparable displacement bytes wrong (`242/246`); the VM initialization and adjacent color store individually lie in the same accepted late allocation phase. Do not move the reservation to function scope.

### Bullet-core phase ownership and exact spawn closure

`PhotoBulletManager::SpawnSingleBullet @ 0x00405A30` is canonical exact.
Keep the five genuine long-lived values in one gapless 20-byte aggregate
`{transformFlags, angle, bullet, i, speed}` so stock VC7 lays out
`speed/i/bullet/angle/transformFlags @ EBP-0x04..-0x14`.  Keep the count-2
speed interpolation as one ternary assigned to `speed`, and the odd/even fan
angle increment as one ternary added to `angle`; both require the target's
shared conditional-expression join temporary.

The former `0x2C` gap at `EBP-0x54..-0x7C` now has positive semantic
provenance.  Do not infer it merely from the equal size of other reservations.
The exact `PhotoItemManager::Spawn @ 0x0041D460` target independently binds
a `0x2C` stock-VC7 phase to the real late `InitializeVm` frontend using the
same underlying bullet ANM initializer.  Applying the same operation-owned
source-local phase to SpawnSingleBullet changes the natural `0xB8` frame to the
target `0xE4`, moves every deeper `$T/tv` home to its target location, and
leaves the emitted semantics unchanged.  Three bounded controls -- phase over
`InitializeVm` alone, `InitializeVm + drawBucket`, and
`InitializeVm + drawBucket + transformSound` -- are byte-identical.  Thus the
minimal accepted owner is `InitializeVm`, not neighboring publication or a
function-scope filler.

The canonical unit counts 2,133 authored bytes and compares 2,169 bytes with the
adjacent nine-entry 36-byte compiler jump table.  All 529 authored mnemonics,
278 EBP operands, all non-relocation bytes, and all 41 body/table relocations
replay exactly.  Adding the helper renumbers only compiler-private labels in
`AdvanceTransformProgram`; a fresh 2,563-byte structural audit proves all
destinations unchanged before manifest identity is refreshed.

`PhotoBullet::AdvanceTransformProgram @ 0x004062B0` remains the independent
positive companion. Its different `0x2C` boundary is before hidden `this` and
is owned by the real final common `++transformIndex`; it should still not be
used as a size-only excuse for other functions.  The useful general rule is
**same operation + independently repeated target phase**, not same reservation
size.

`PhotoBullet::UpdateBoundaryBounce @ 0x00407440` is now canonical exact for
all 469 authored bytes and all seventeen relocations.  The formerly isolated
seven-byte sequence at `0x004075AE..0x004075B4` is not modeled as a literal
`magnitude = magnitude` source assignment.  TH08's exact ancestor at
`0x00432830` supplies the missing provenance: it publishes the stored bounce
speed bits first through `this->speed`, then copies that value into the local
`magnitude` before rebuilding velocity.  TH095 removes the member-speed store,
but its target still contains two compiler-visible publication steps at one
local address.

The accepted source therefore uses one four-byte union with distinct semantic
roles `bounceSpeedBits`, `magnitudeBits`, and `magnitude`.  It assigns the stored
bounce-speed bits to the first role, publishes that role to `magnitudeBits`, and
passes the float view to `FromAngleMagnitude`.  VC7.1 overlays the two integer
roles at `EBP-0x04`, naturally emitting the target
`member -> local; local -> same local; local -> argument` sequence without an
inert named local, function-scope padding, or assembly.  This exact
representation replays 401/401 comparable bytes and all seventeen relocations.
It is compiler-observed source shape backed by the TH08 two-publication
lineage; it is not evidence that ZUN literally wrote a union, and it does not
license arbitrary self-assignment as a matching technique.  The retained
negative controls remain useful: a direct TH08 member-speed port is 480 bytes,
a force-inlined union-return producer uses a `0x14` frame and only 371/401
comparable bytes, an integer-return producer folds to 462 bytes, and a helper
with a genuine extra float local reaches 469 bytes with the wrong frame.
A cold `BulletManager.obj` rebuild leaves 33 sibling units directly exact.  The
two table-bearing siblings, `SpawnSingleBullet` and `AdvanceTransformProgram`,
remain structurally exact across their complete 2,169-byte and 2,563-byte
body-plus-table extents; only compiler-private `$L` identities are renumbered,
and every relocation still solves to the same target destination before the
manifest-only symbol refresh.

### ZUN sound-wrapper provenance and live-local aggregates

The `zwave.cpp` batch separates origin from byte matching. The header retains
Microsoft's DSUtil copyright and marks ZUN's class extensions. The first eighteen
functions whose target behavior consumes those extensions—fade/play state,
notification size/event state, `ThBgmFormat`, archive base offsets, raw file
handles, or the custom refill loop—are credited as authored. Five unchanged
DSUtil scaffold bodies and the VC7.1 scalar deleting destructor are classified
as exclusions even though the same object reproduces their structure. Do not
promote a library-derived body merely because it compiles exactly.

Three positive frame oracles use only values that participate in target code.
`InitSoundBuffers` needs the live `{j, notify, notifications, i}` ordering;
`CStreamingSound::Reset` needs `{hr, restored}`; and the 998-byte
`HandleWaveStreamNotification` hub needs its twelve API outputs and control
values in target stack order. These aggregates are legitimate because every
member is read or written by the reconstructed behavior. They are not a license
to model the instruction-unreferenced `0x2C` gaps still present in projectile,
ECL-callback, or effect residuals.

Changing the partial-fade call order in `SoundPlayer.cpp` renumbered nine
compiler-private `$Lxxxxx` relocations in the already-exact 2,525-byte
`ProcessQueues` switch owner. A cold-object audit proved that every relocation
offset, type, destination, and all compared bytes remained unchanged before
refreshing only those local symbol names. All 27 `SoundPlayer.cpp` units and
all eighteen new `zwave.cpp` units then replayed exactly.

The preceding manager/base-sound batch adds four more authored units. Both
`CreateStreaming` variants need one fully live aggregate in target order:
`{notify, hr, bufferDescription, soundBuffer, waveFile, notifications,
bufferSize}`. `Initialize`, `SetPrimaryBufferFormat`, and `CSound::Play` use the
same rule at smaller scale; every aggregate member participates in real target
behavior. The file-backed creation failure path additionally performs
`delete waveFile; waveFile = NULL;`. The second statement is target-observable
ownership cleanup, not filler: omitting it produces an 855-byte body, while
the complete source reproduces all 862 target bytes and fifteen relocations.
The two creation paths, the ZUN-extended base constructor, and `Play` add 2,131
authored bytes. Eight structurally exact Microsoft DSUtil bodies and the
compiler-emitted base scalar deleting destructor remain exclusions.

### Residual compiler-context negative oracles

Do not assume an exact-sized stack-home residual means the compile profile is
wrong.  A guarded stock-VC7.1 sweep across PhotoGame, BulletManager,
ResultScreen, PhotoEffect, and FrontEnd showed that `/Z7`, `/GX`, `/EHs`,
`/G6`/`/G7` where accepted, `/Ot`, `/Zp4`/`/Zp8`, `/Oy-`, and removing
`/GF`, `/Gy`, or `/Oi` either preserve the exact guards while leaving the
residual unchanged, or fail the guard.  `/EHa`, `/Os`, and `/Ob0` are likewise
not alternate exact profiles for these lanes.  TH08's `/Yu"th_pch.h"` ancestry
was tested separately: a minimal ABI-compatible PCH leaves the PhotoGame
constructor residual unchanged and breaks an already-exact large caller.

When auditing a target frame, count address escapes as well as direct EBP
accesses.  A local buffer may appear to be a large unreferenced range when only
its base is formed with `lea` and then passed/iterated indirectly.  Conversely,
intervals with neither direct references nor an EBP-base `lea`/escaped pointer
remain compiler-reservation evidence; do not synthesize storage for them.

The compiler-storage rules below are kept as a record of the experiments. The
holes they describe are reservations of real inline functions, and no source
contains compiler-storage arrays any more; see [Stack frames under
VC7.1](#stack-frames-under-vc71-name-buckets-and-inline-reservations).

Target-attested compiler storage has one narrower positive rule. The paired
`PhotoStraightLaser::Initialize @ 0x0041E0C0` and
`PhotoRotatingLaser::Initialize @ 0x0041F380` targets independently expose
the same two `0x30` frontend phases: a `0x2C` instruction-unreferenced
reservation followed by the hidden `AnmVm *this` home used by
`SetBlendModeAdditive`. A source-local `__forceinline` phase containing exactly
that `0x2C` compiler-storage reservation reproduces both active-home sequences
`EBP-0x30/-0x60/-0x64`, both original instruction counts, and all relocation
destinations, closing the 500- and 450-byte bodies exactly. Accept this pattern
only when the reservation size and phase boundary are independently repeated by
multiple target functions (or equivalent direct source provenance), the phase
contains a real semantic operation, and full byte/relocation replay stays
unchanged. Do not move the storage to arbitrary function scope or infer a size
from frame arithmetic alone.

Legacy units that happen to match by isolated unused declarations are still not
new-source oracles. The current exact `SetAndExecuteScript` source has two unused
manager pointer declarations: removing one shrinks its 0x14 frame to 0x10, and
removing both shrinks it to 0x0C; TH08 source has neither declaration. The
legacy PhotoStage display helper similarly contains an explicit unknown stack
array, but has no independent paired-target phase evidence. Keep those shapes as
historical compatibility debt; the laser rule above is deliberately narrower
and does not permit general inert locals or frame filler.

Two smaller exact units sharpen the same rule. `AsciiManager::Reset @ 0x004010F0`
contains two real, repeated `InitializeAndSetSprite` expansions. A shared
source-local `__forceinline` phase with an eight-byte compiler reservation must
wrap **both** call sites: wrapping only the second leaves the outer allocation
phase eight bytes short, while wrapping both reproduces the target homes and all
394 bytes. `PhotoPlayer::Initialize @ 0x0042ECA0` instead has one real
`ZunTimer::operator=(-1)` expansion. Binding the target-observed `0x2C`
reservation to that assignment phase moves only the hidden timer receiver and
outer `this` to `EBP-0x30/-0x34`, preserving the original 392-byte instruction
sequence and all sixteen relocation destinations. These are phase-local
compiler-storage oracles, not size-driven filler: the storage must be attached
to the semantic inline operation that owns the displaced hidden temporary, and
a partial/wrong-phase variant is a required negative control.

The same discipline applies at constructor and tail-call boundaries.
`PhotoPlayer::PhotoPlayer @ 0x0042EA70` already has every member-
construction temporary in the correct target home; only the authored constructor
body receiver is twelve bytes too shallow. Put the real `DebugPrint`, full-object
`memset`, and singleton publication in one source-local `__forceinline` body phase
with the target-attested 12-byte reservation. VC7.1 then preserves all member
construction code and moves only the body receiver to `EBP-0x40`, reproducing all
331 bytes. `AnmLoaded::InitializeVm @ 0x00404B80` is the complementary tail-phase
oracle: its nine `Float3` temporary homes are already exact, so an eight-byte
phase must wrap only the final real `SetAndExecuteScript` expression. Wrapping the
whole initializer moves every vector temporary and is explicitly wrong. Prefer
the smallest semantic phase that owns the mismatched hidden receiver; never wrap
a larger body merely because its total frame delta has the right size.

A pinned VC7.1 follow-up on `InitializeVm` found that the direct call and
an inline helper without the reservation both emit 218/222 matching bytes.
Only the frame-size byte and three receiver displacements differ: both
allocate `0x28` and home `this` at `EBP-0x28` instead of `EBP-0x30`.
The two call relocations and all nine vector homes stay fixed. A named
script pointer, an inline lookup, and a borrowed-script frontend each emit
228 bytes instead of 222. These forms do not yet replace the eight-byte
emission phase. Evidence: `.analysis/anm-loaded-frame/variants.log`.

`ResultScreen::ResultScreen @ 0x004264B0` adds the member-construction variant.
Do not distribute a target frame delta evenly across repeated members. The target
keeps the earlier `ResultScreenTimer` receiver at `EBP-0x10`, then reserves one
0x18 phase before the first `ResultScreenReplayCursor` only; its receiver lands at
`-0x2C`, the ordinary second cursor immediately follows at `-0x30`, and outer
`this` is `-0x34`. Giving both cursor constructors 0x0C storage produces the wrong
first receiver at `-0x20`. The exact source therefore keeps the default cursor
constructor untouched and uses a source-only overload solely for the first member
construction phase. Separately, the timer constructor must preserve the target's
real store order `current = 0; previous = -999999; subFrame = 0`. This is a
positive oracle for a target-proven distinct member-construction phase, not a rule
for adding storage to every repeated member. Shared-header changes require cold
replay of all canonical consumers; FrontEnd and Help only renumbered compiler-local
labels, with their complete 3009/2378-byte compare extents and destinations unchanged.

`UpdatePhotoResultScreen @ 0x004294C0` shows why a residual frame delta must be
partitioned by owner before adding any source-local phase. Its apparent `0x2C`
difference is **not** one phase: the real previous-photo interrupt expression
(`photoCursor.GetPrevious()` followed by `SetInterrupt(3)`) owns `0x24`, while
the following current-photo `SetInterrupt(2)` expression owns another `0x08`.
Adding only the first phase places its compiler temporary exactly at
`EBP-0x48` but leaves every later home eight bytes shallow; adding both makes all
stack homes exact without changing the 1,323-byte instruction/relocation topology.
After stack allocation was solved, three remaining one-byte displacement differences
identified a shared data-layout error rather than compiler noise. The persistent
`0x60` best-shot image is the alternate view of the scene-score union at save-data
`+0x460`, so its live fields begin at `+0x10`, not `+0x00`. Fix the shared ABI
(`score/metadata/replay/slow/stage @ +0x10/+0x18/+0x3C/+0x48/+0x4C`) instead of
patching three call-site constants. Cold replay of ResultScreen, ScoreData, ScoreLoad,
and FrontEndLifecycle remains exact. This is the preferred sequence: solve semantic
phase ownership first, then treat any surviving coherent displacement pattern as a
possible shared-layout fact.

### Minimal semantic-phase placement across cursor, worker, background, and factory code

Four exact closures reinforce a strict rule: attach target-attested compiler
storage to the **smallest real operation** where hidden receiver/temporary homes
begin to diverge, not to a convenient function tail.
`ResultScreen::PrepareBestShot @ 0x004292D0` wraps only
`photoCursor.Set(bestShot)` with a `0x38` phase; including the later photo-count
and visibility loop is a five-byte negative oracle. `Background::SetPhotoArea @
0x00404950` has no competing authored locals, so its complete real camera-bound
and three-VM body is the semantic phase; `0x84` storage moves only the receiver
to `EBP-0x88` while preserving all 52 mnemonics.

Construction and ownership phases need the same precision. `Supervisor::StartupThread
@ 0x004242B0` uses a source-only tagged `DummyMidiTimer` constructor with eight
bytes of construction storage; operator-new and post-construction temporaries stay
in their original homes while only the constructor result and worker receiver move.
`PhotoEffectManager::Spawn @ 0x0041DBD0` keeps both `new` expressions and
virtual `Initialize` calls untouched; its two real inline `Append` operations own
eight- and twelve-byte case-specific phases, placing both previous-tail locals and
the later factory homes exactly. All four functions replay full bytes and
relocations. A matching total frame size alone is not evidence: prefer the phase
whose wrong-side control (broader helper, whole body, or adjacent operation) has
been explicitly tested and rejected.

`InitializeGameResultScreen @ 0x00428590` adds a two-phase result-entry oracle.
Keep timer/speed/flag setup in the caller, move the real capture-manager snapshot
and capture-rectangle initialization into a source-local `__forceinline` helper,
and spell the already-initialized branch as an empty positive arm plus `else`.
This preserves the target shallow timer/capture homes and its `jl short; jmp short`
layout. The final `replayCursor.Set(0)` alone owns a separate `0x90` target-attested
phase; putting that storage around capture setup or the whole initializer moves the
wrong temporaries. Together these two semantic boundaries reproduce all 788 bytes
and eighteen relocations. Do not infer sibling phase sizes from this function;
replay and photo each require independent target allocation evidence.

`InitializeReplayResultScreen @ 0x004288B0` is the mixed-address and branch-phase
companion. Keep the primary ANM calls for VMs `1/7/9/10/8/19/20` in the indexed
`GetResultVm` form: VC7 deliberately emits the constant `imul index,0x2CC` chains
seen in the target. The auxiliary text VMs `21/22` are different; use direct
`&resultScreen->vms[N]` addresses and direct glyph member stores, and repeatedly
materialize `selectedGroup` plus `nextSceneByGroup[selectedGroup]` instead of
caching `group/scene` locals. That source shape recovers all 320 target mnemonics.
The frame then splits into two target-attested branch phases. The normal branch's
real replay timestamp/score tail owns `0xA0` compiler storage, leaving the normal
`replayCursor.Set(0)` pointer shallow at `EBP-0x0C`. The extra branch keeps direct
`Set(1)`, then a source-local helper containing its real count/aux-ANM/glyph/text
tail owns `0x58`, placing that cursor pointer at `EBP-0xB0`, outer `resultScreen`
at `-0x10C`, and the two compiler Set-result homes at `-0x110/-0x114`. Wrapping
the two `Set` calls themselves with the same total storage is the required negative
control: it gets the `0x114` frame but places both cursor pointers wrong. The
branch-owned form replays all 1,489 bytes and all 43 relocations exactly.

`FrontEndLifecycleView::~FrontEndLifecycleView @ 0x00445AA0` closes the queue-drain ownership rule.
Use distinct real loop indices for replay deletion and pending-preview cleanup, and keep
replay-list/mission/pending pointers in source-local ownership helpers. For each preview
queue, leave `Size()` in the caller's `while` condition. The inline drain helper owns one
real four-byte compiler phase and must pass `queue->Pop()` directly into a separate
free-consumer helper; naming the Pop result or calling `_free` directly changes codegen.
The same surface already proven by `UpdateMainMenu` now reproduces both target queue
slots, all 503 bytes, and nineteen relocations. This is a cross-function positive oracle
for queue ownership chronology, not permission to insert standalone four-byte locals.

`InitializePhotoResultScreen @ 0x00428E90` extends the result-entry phase rule.
Reuse the shared capture-manager phase proven by the game initializer, but keep the
photo-only ownership separate: normal mode materializes a real replay-cursor pointer
for the disabled-scene update, while extra mode routes only `replayCursor.Set(1)`
through a source-local `__forceinline` phase with `0x48` target-attested storage.
This yields the exact shallow homes at `EBP-0x04..-0x14` and deep lane at
`EBP-0x60..-0x70`; using `0x4C` is four bytes too deep because the disabled-cursor
pointer already owns one real dword. Write VM 13 color directly through
`resultScreen->vms[13]`, not `GetResultVm`, and place the cast as
`(f32)(numerator / denominator) * 100.0f`. The cast-before-multiply form makes VC7
store the ratio compiler temporary before the m32real multiply, reproducing the
target `fst; fmul dword; fsubr dword` sequence. All 1,073 bytes and thirty-three
relocations then replay exactly.

### ResultScreen Draw: patched `var_order` as oracle, stock VC7 as proof

`ResultScreen::Draw @ 0x00429C80` is the positive companion for recovering a
large unoptimized local order without using the TH08 patched compiler in the
canonical build. The TH08 reconstruction can compile an exact diagnostic with
`#pragma var_order`, but stock VC7.1 build 3077 intentionally ignores that
pragma. Treat the patched result only as an ordering oracle: it establishes the
shallow-to-deep order of the 28 real Draw locals (`i`, the replay-list buffers
and position, replay-name buffers and position, keyboard temporaries, then the
nine score/text positions). A stock-compiler calibration function with live
address-taken dword locals supplies identifier buckets in the same rank. Back
each semantic local with the corresponding bucket and keep a semantic macro
alias around Draw; build 3077 then reproduces the target physical order without
patched compiler behavior, padding, assembly, or dead locals.

The remaining `0x0C` allocation belongs to the best-shot frontend, not to
function scope. The target stack gap is adjacent to the real
`ResultPhotoDataView::FindBestShot` call. With the recovered local rank, bounded
stock-compiler controls using `0/4/8/12/16` bytes at that phase yield
`2065/2067/2069/2133/2069` matched comparable bytes respectively; only twelve
bytes replay all `2133/2133`. Moving the same twelve-byte phase to the total-score
helper leaves eight comparable bytes wrong, and moving it to the ordinary-shot
helper leaves four wrong. The best-shot-line helper remains exact because it is
part of the same target frontend allocation phase. This is a narrow semantic
phase oracle: do not move the reservation to function scope or reuse its size in
unrelated code.

The canonical `result-screen-draw` unit compares the 2,573 authored bytes plus
both adjacent switch tables for a 2,605-byte extent. All 2,605 compared bytes and
all 118 body/table relocations replay exactly under stock VC7.1. Adding the Draw
helpers renumbers twenty-two compiler-private `$L` symbols in the already-exact
`ResultScreen::Update`; a cold relocation audit confirms every one of its 186
offsets, types, addends, and target destinations is unchanged, so only those
manifest-local symbol identities are refreshed.

### ResultScreen state-dispatch phase ownership

`ResultScreen::Update @ 0x00426BF0` is the large positive oracle for separating
frame phase ownership from loop-local ownership. Its `0x18C` target frame delta
is exactly two semantic phases: `0xB0` on the state-13 photo-result
`SetState(5)`/timer reset and `0xDC` on `replayCursor.Disable(1)`. Do not place
either reservation at function scope; the single-phase controls leave the other
late lane off by exactly the complementary amount. Once both phases are in
place, the remaining seven real loop indices must not all share caller scope.
Put only the first four early 21-VM interrupt loops in one source-local
`__forceinline` helper and leave the later two range-3 interrupt loops plus the
final ExecuteScript loop in the caller. VC7.1 then interleaves the four helper
indices with nine anonymous receiver temps while the three caller indices stay
shallow, reproducing every home without padding. The accepted unit owns 6,471
authored bytes and compares the adjacent 80-byte tables for a 6,551-byte exact
extent with all 186 relocations.

### Background stage-script phase ownership

`Background::RunStageScript @ 0x00403440` is the large exact oracle for a
phase-local compiler reservation combined with target-significant scalar
backing names. Keep `stageTime` as a real value, but obtain it through a
source-local pointer producer so it lands at target `EBP-0x70`. Case 14 alone
owns the former `0x2C` gap: pass the real `AnmVm *` into a force-inline helper
that carries the reservation and clears `visible`; passing `(background,
index)` is four bytes too deep. The semantic interpolation-slot and inner color
channel indices use the compiler identifiers `colorIndex` and
`interpolationIndex` respectively; expose readable aliases instead of swapping
the semantic comments. Background must also use a local timer-reset helper that
writes `current`, `subFrame`, then `previous`; changing the duplicate shared ANM
timer would risk exact consumers outside this subsystem. With these shapes the
5,129-byte body, adjacent 100-byte compiler data, all 1,100 mnemonics, 517 stack
home references, and 117 relocations replay exactly.

### Scene-selector declaration order and PhotoStage display chronology

Two independent `SceneSelectControllerView::UpdateSceneSelect @ 0x00447D00`
VM-construction phases show the same stock-VC7.1 declaration-order rule.  Each
phase computes three real scene VM indices and then performs the runtime work in
first/second/third order.  Declaring those three integer locals in
third/second/first order, while leaving every assignment and `CreateVm` call in
first/second/third order, improves the exact-sized 16,066-byte probe by three
comparable bytes in the initial-scene phase and by another three bytes in the
new-group phase.  Other declaration permutations form bounded negative
controls.  This is the same declaration-order-versus-runtime-order distinction
seen in the extended ECL lane; it does not license dead locals or arbitrary
`var_order` guesses.  The current best diagnostic remains non-exact at
13,846/13,986 comparable bytes, so do not promote it yet.

`PhotoStageDisplayView::Build @ 0x0042C5C0` is now authored-instruction
complete under stock VC7.1.  Its thirteen shallow dwords are all live semantics,
and their target layout is fully recovered without padding: `displayVmCount @
EBP-0x04`, `displayPosition.x/y/z @ -0x10/-0x0C/-0x08`, the three-float digit
position @ `-0x1C/-0x18/-0x14`, `photoPositionCopy.x/y/z @
-0x28/-0x24/-0x20`, `displayRowDelay @ -0x2C` (then called `renderMode`),
`digit @ -0x30`, and the live
leading-digit state @ `-0x34`.  Reuse the calibrated stock-compiler hash buckets
from exact `ResultScreen::Draw`: the semantic aliases `displayVmCount` and
`digitPosition` are backed by `resultDrawBacking022` (bucket 0) and
`resultDrawBacking000` (bucket 6) respectively.  Both objects are fully read and
written; the identifiers select physical rank only.

Several ordinary C++ source shapes close the remaining instruction-topology
residuals.  Copy the eight score dwords as one POD value so VC7 materializes the
RHS in ESI before the destination in EDI.  Copy `entryPosition` into one live
three-float POD, then assign each overlay `positionOffset` through the compiler's
implicit `Float3` copy assignment; this keeps the POD lifetime/order while
emitting one destination base plus three scalar stores at all six sites.  The
hundreds branch also writes the target-visible leading-digit state.  After the
overlay digits, restore the full working position from `photoPositionCopy` and
then add 16 to Y.  The first bonus row increments the display delay by four
rather than assigning eight, the four hand-written final row tails use
`delay += 4 -> X reset -> Y += 12`, and the final three boundary components
are copied as one contiguous `Float3`.  Keep the already-proven precomputed tens
and ones.  Together these rules produce exactly 2,234 instructions, the target's
complete mnemonic sequence.  After normalizing relocation targets, branch
destinations, and EBP-relative stack displacements, 2,233/2,234 instructions
also match in register/memory/immediate form; the sole residual is the prologue
frame allocation (`0x1A8` source versus `0x2B0` target).

Do not treat that final frame delta as permission for a compiler-storage array.
The target has no EBP/ESP references anywhere in `EBP-0x38..-0x13C`, a full
`0x108` interval.  Its shallow semantic locals end at `-0x34`, outer `this` is
at `-0x140`, and all 92 genuine per-emission `AnmVm *` homes occupy the deeper
lane.  The current policy-clean source emits all 2,234 target mnemonics but is
gapless at frame `0x1A8`.  `PhotoFrontManager::Initialize` independently
repeats this exact shallow-to-hidden-`this` `0x108` boundary and is now an exact
positive oracle, so the reservation size/boundary is independently attested.
However, Build still needs a correct semantic source placement: a plain phase on
the first display emission reaches the target 8,560-byte extent but leaves 51
comparable bytes wrong, early score ownership grows to 8,632 bytes, and broad
AddDisplayVm/pointer/reference alternatives also regress.  Do not promote Build
merely because the reservation is now corroborated; zero-byte replay and the
correct operation-owned phase remain mandatory.

For `PhotoStage::Update @ 0x0042AD60`, the crop and opening
instruction topology is now closed without dead locals.  The target's two
coordinate copy pairs are real value snapshots: compute `rawLeft/rawTop`, copy
them to `left/top`, and reuse the raw values for `right/bottom`.  This truthful
source generates the four formerly missing copy/reuse instructions.

For the opening nested VM traversal, express the actual layout as eleven
strided display rows beginning at state `+0x44`.  A row contains
`primaryVms[6]`, immediately followed by `overlayVms[6]` because
`6*sizeof(AnmVm)==0x10C8`, then the real-layout `0x84` tail to the next
`0x2214`-byte slot.  Direct indexing through that typed view emits the target's
two-stage address formation (`i*0x2214 -> display base -> j*0x2CC`) and reaches
1,172/1,172 target mnemonics.  Pointer caches, references, member pair helpers,
byte-pointer arithmetic, and tail/display accessor variants either spill a
non-target pointer or let VC7 over-fold the two indices.

The stronger private probe is now exact-sized at 5,309 bytes, keeps all
1,172 target mnemonics, and matches **4,725/4,789** non-relocation comparable
bytes; the source-labelled crosswalk places **354/413** paired EBP operands
exactly.  The decisive correction was to stop treating the capture/update locals
as unrelated nested-scope accidents.  The target owns one contiguous live-local
lane from `EBP-0x04` through `-0x80`, in order: `i`, `j`, `k`, `rawTop`,
`rawLeft`, `top`, captured `vm`, `bottom`, the 12-byte capture position,
`right`, the read byte, the 20-byte texture-clear aggregate, frame-10 index,
frame-35 VM/index/12-byte position, two VM/index fade pairs, the final execute
index, and the 12-byte entry position.  A build-3077 patched-`var_order` probe
first proved that complete physical order.  More importantly, the same 22 homes
are reproduced under the **stock** 13.10.3077 frontend by using the already
exact `ResultScreen::Draw` backing buckets together with that oracle's reverse
(deep-to-shallow) declaration chronology.  Thus the real-local closure no longer
depends on the patched compiler.

Two additional source-shape fixes are independently positive.  The frame-35 Y
coordinate is a real by-value inline phase: computing the Y expression as the
`f32` argument of a tiny position-writing frontend reproduces the target
materialize-Y, then X/Y/Z-store order without a temporary `Float3`.  The initial
`PhotoAnmVmIdValue(0)` comparison likewise belongs behind a no-storage inline
`IsZero` frontend; this rotates the target four CreateVm sret homes ahead of the
zero-value temporary.  These changes raise the exact-size replay through
4,706/4,789 and 4,719/4,789 to the current 4,725/4,789 checkpoint.

The remaining reservation is still **diagnostic**, so the function is not
promotable.  A 4-byte version of the old capture reservation is a useful split
phase oracle: together with the target score-local order it makes the entire
early compiler family `EBP-0xA4..-0xBC` exact (`captureSlot`, manager receiver,
three following temps, captured score, and global-state pointer).  The old
8-byte reservation therefore conflates at least two source lifetimes rather than
proving one 8-byte capture object.  The two strongest remaining cross-class
values are the entry-X ternary temporary (source around `-0xFC/-0x100`, target
`-0xA0`) and the best-shot `recordSlowRate` pointer (source around `-0xC0/-0xC4`,
target `-0x108`).  Return/out-parameter entry-X helpers, named entry-X locals,
whole entry-position frontends, direct slow-rate block locals, pointer/reference
slow-rate forms, and a four-byte wrapper value are bounded negatives.  The two
fade-alpha families are also insensitive to free/member helper form, nested
helper/block scope, calibrated local names, and ordinary `var_order`.  Do not
reopen those dimensions; the next acceptable closure must explain the two
cross-class values and replace the diagnostic split-phase bytes with genuine
operation ownership.

A later stock-3077 probe closes the remaining **instruction-visible** allocation
residual without padding.  Model one fade operation as a fully live 16-byte
aggregate `{interpolationMode, initialAlpha, endTimer, currentTimer}`.  All four
fields are consumed: `currentTimer` and `endTimer` point at the two real
`ZunTimer` members and perform the target `current/subFrame/previous` stores,
while `initialAlpha` and `interpolationMode` feed the final VM fields.  Because
VC7 allocates the aggregate downward, this field order yields the target physical
homes `currentTimer -> endTimer -> initialAlpha -> interpolationMode` at both
fade sites while preserving the original operation order.  The resulting private
body is structurally exact: **5,309/5,309 bytes, 4,789/4,789 comparable bytes,
1,172/1,172 mnemonics, and 413/413 paired EBP operands**.

This is still not a promotion by itself.  The structural-zero-diff source retains
one previously diagnostic eight-byte compiler phase.  Its placement is strongly
constrained but its semantic owner remains unproven: keeping all eight bytes on
the slow-rate publication is zero-diff; moving all eight to captured-score gives
4,784/4,789; splitting score/slow as four plus four also gives 4,784/4,789;
placing all eight on capture request or splitting capture with score/slow falls
to 4,762/4,789.  The zero-diff stack map leaves the two unreferenced dwords at
`EBP-0xC4/-0xC0`, between the frame-10 compiler-temp family and the two live
captured-score locals; the slow-rate pointer/value temps themselves are much
deeper at `-0x108/-0x10C`.  Therefore slow-rate placement is a compiler-phase
control, not provenance that those eight bytes belong to slow-rate.  Exact credit
remains withheld until a repeated target or direct source owner explains that
phase.

The phase location is now substantially tighter than that earlier slow-rate
control.  Remove the slow-rate reservation entirely and attach an eight-byte
phase to only the **first**, frame-10 `GetPhotoIndex()` frontend: stock 3077
again reaches structural zero-diff (`5,309/5,309`, `4,789/4,789`,
`1,172/1,172`, `413/413`).  Putting the same eight bytes on the frame-35
`GetPhotoIndex()` leaves exactly two displacement bytes wrong (`4,787/4,789`);
using two four-byte `GetPhotoIndex()` phases has the same `4,787/4,789` result
and pins the sole root to the frame-10 getter result at source `EBP-0xC4` versus
target `-0xC8`.  The specificity controls are strong: eight-byte phases on
`GetPhotoLimit()` regress to `4,576/4,789` or `4,755/4,789`, and wrapping the
frame-10/frame-35 `SetInterrupt` operations changes the body extent to
`5,319/5,318` (both `5,334`).

This still does **not** satisfy the same-operation/repeated-target promotion
rule.  Exact ECL integer/float operand resolvers independently read the same
`camera.photoIndex @ +0x29E4` field with ordinary four-byte compiler result
homes, while exact `PhotoGameTask::Update/DrawHud` read the same counter
through ordinary field/aggregate copies; none repeats the eight-byte getter
phase.  Treat frame-10 `GetPhotoIndex()` as the current unique zero-diff owner
hypothesis, not accepted provenance.


The isolated VC7.1 `var_order` port is useful only as a diagnostic local-order
oracle.  Build-3077 micro tests prove it can reorder ordinary named locals, but
member hidden `this` is absent from the hooked `Scope::Add` list: member tests
report zero pre-existing entries, explicit-local ordering leaves `this` fixed,
and manually feeding the `this` keyword to the port reaches a compiler internal
error.  A 2026-09-06 control against the **actual TH08 MSVC7.0 patched frontend**
removes an older assumption: that patch also does not parse or order keyword
`this`.  Instrumented `ScanList`/`Scope::Add` runs accept `apple,zebra`, then
emit C4081 at a leading or trailing `this`; hidden receiver storage never enters
either ordinary ordering list.  Historical TH08 pragmas ending in `this`
therefore document ordinary-local order plus the compiler's natural receiver
placement, not an explicit hidden-receiver control.  In
`PhotoStageDisplayView::Build`, explicit-local var-order consequently leaves the
7,245/7,288 private replay unchanged and cannot solve the sole receiver
residual.  Keep the stock VC7.1 compiler as exact-match proof; use patched
frontends only to test ordinary-local ordering hypotheses.


### Residual phase attribution: SceneSelect, ANM lifecycle, and best-shot loading

`SceneSelectControllerView::UpdateSceneSelect @ 0x00447D00` now has a bounded
repeated-callsite proof for two of its four private allocation controls.  The
exact-sized 13,846/13,986 diagnostic contains two separate source-local
`groupCursor.GetCurrent()` phases, each reserving `0x10` bytes.  Removing only
the first drops replay to 13,227 comparable bytes, removing only the second to
13,150, and removing both to 13,142, while the full two-phase form keeps all
3,637 target mnemonics.  The same operation, same reservation size, and
independent partial controls make these two call sites analogous to the
repeated-callsite `AsciiManager::Reset` oracle.  Do not generalize the result to
all `GetCurrent()` calls.

The selector's remaining 20-byte queue interval is not yet attributable to a
policy-compliant semantic owner.  Removing its private `4+16` aggregate storage
changes the extent to 16,075 bytes.  Replacing it with clean branch-local queue
lifetimes preserves all 3,637 target mnemonics but leaves a `0x3CC` frame.
Four real `SceneValueQueue::Pop()` call-site phases restore the target `0x3DC`
frame, both with and without the clean lifetimes, but the early/late queue homes
still land on the wrong sides of the interval; a fifth Pop phase is four bytes
too deep.  Frame size alone is therefore insufficient evidence.  The adjacent
four-byte `stateTimer.Reset()` control likewise lacks an independent same-owner
positive oracle because later Reset call sites do not repeat it.

The policy-clean queue decomposition has now been exhaustively bounded on the
13,846-comparable-byte source shape.  The six semantic Pop sites are the five
contiguous group-drain queues plus the later loaded-scene queue.  Any four
4-byte Pop phases give the target `0x3DC` frame, while any five give `0x3E0`.
All fifteen four-of-six choices preserve the full 3,637-mnemonic sequence but
produce the same 16,075-byte extent: the only size excess is three long-form
references to one queue value at source `EBP-0x84` versus target `-0x80`.
Moving each of the seven genuine late-queue fields in turn into the early queue
aggregate restores the 16,066-byte extent, but every such candidate falls to
13,135/13,986 comparable bytes.  Therefore neither Pop-callsite selection nor a
single truthful queue-lifetime transfer reproduces the private `4+16` layout;
do not repeat these 15+7 bounded searches or reintroduce unused aggregate
fields.

The ANM lifecycle create trio supplies a translation-unit negative oracle.
Moving only `CreateVm`, `CreateVmAtScreen`, and `CreateVmAtWorld` into an
isolated stock-VC7.1 TU leaves their six displacement residuals byte-identical
at 119/125, 138/144, and 123/129 comparable bytes.  The earlier isolated `AddVm` 230/236 result is superseded by the exact closure below.  The common create-function `0x14`
reservation remains function-internal frontend allocation behavior, not crowded-TU folding like
`ScreenEffect::DrawSquare`.

`SceneSaveDataView::LoadBestShotForScene @ 0x00435E90` was previously bounded at the allocator/ESI frontier. That diagnosis is superseded by the exact closure recorded below. The still-useful source-order oracle remains: spell pixel size as `width * height * componentCount`, because stock `/Od` build 3077 materializes the operands in target order `componentCount(byte) -> height(word) -> width(word)`.

### Superseded Background stage-loader allocation diagnostic

`Background::LoadStageDataInner @ 0x00402C80` separates authored source shape
from an unresolved compiler frame lane. The target explicitly snapshots
`g_BackgroundStageDataSize` to `EBP-0x10` before the first `malloc`, and snapshots
`stageData->quadCount * sizeof(AnmVm)` to `EBP-0x14` before the VM-array `malloc`.
Keep those as real semantic `stageDataAllocationSize` / `stageVmAllocationSize`
values, and do not create a source-visible `BackgroundStateView *background`
alias: repeated `this` conversion reproduces the target hidden receiver. This
yields the exact 523-byte extent and all 163 target mnemonics.

The target still has no references in `EBP-0x18..-0x40`, a separate `0x2C`
interval before hidden `this @ -0x44`. TH08's ancestor has only object/quad/index
locals and supplies no direct owner for that lane. This was a useful negative
oracle, but its instruction to keep the function non-exact is superseded by
the later “Background stage-VM allocation frontend closes
LoadStageDataInner” result in this document. Do not turn the old `0x2C`
diagnostic into an inert local or reopen the closed unit from this snapshot.

### Controller and Background residual allocator diagnostics (2026-09-03)

`Controller::GetInput @ 0x00419AE0` now has a complete real-local rank oracle.
After the 256-byte keyboard array the target physical order is
`buttons/inputSlot/result/bitIndex/repeatMask/currentBits/inputIndex @
-0x104/-0x108/-0x10C/-0x110/-0x114/-0x118/-0x11C`. Stock VC7.1 semantic
aliases plus the real currentBits/repeatMask declaration order reproduce all
579 target stack operands. Identifier coordinate sweeps leave that state
unchanged: the body stays 2,655 bytes with all 579 target mnemonics but only
242/579 register tuples. The scratch-register cycle begins at the first
`KEYBOARD_KEY_PRESSED` expression immediately after `GetKeyboardState`.
Replacing `buttons |= expr` with either ordinary assignment ordering changes the
mnemonic tree. Diagnostic function-scope 0/4/8/12-byte storage never changes the
242/579 register score; 4/8 bytes merely move the real homes. No accepted target
repeats the final eight-byte tail after the deepest referenced local, so this is
not a storage exception.

A 2026-09-07 bounded lifetime oracle also tested natural block ownership for
`HRESULT inputResult`, the repeat-loop index, and the two loop-carried masks,
including their combined scope and the TH08-style DirectInput-local result.
Every compiling variant remained 2,655 bytes with 579 instructions and began
the Win32 publication in `EAX`; none reached the target `EDX -> EAX -> ECX`
phase or closed the 2,662-byte extent. Keep this negative result as a closed
source-shape test; do not add block locals merely to alter register chronology.

`Background::RenderObjects @ 0x00402F60` is now canonical exact for all 565
authored bytes.  The closing source shape comes from the exact TH08 ancestor,
not an identifier or frame-size sweep.  TH08's original `RenderObjects` keeps
the current VM at function scope and dispatches `switch (curQuad->type)` with
the rendered case body directly inside the case.  Rebuilding that source with
TH08's patched MSVC 7.0 compiler shows hidden `this` immediately before the
switch controlling `tv`; the full exact TH08 object likewise records the
ancestral stage-quad workspace and the same `this -> tv` chronology.  Porting
that structure to the TH095-only opcode-0 renderer fixes the former reversed
`opcode -> this` allocation class while preserving all 160 target mnemonics.

The target still owns one compiler-only allocation interval in the real opcode
frontend.  Under stock VC7.1 build 3077 the ancestral workspace declaration
block contributes `0xA0` before hidden `this`; the TH08 compiler's equivalent
source physically spans `0xA4`, while the TH095 target requires `0xA8` and then
`this @ -0xE8`, switch `tv @ -0xEC`.  A source-local eight-byte reservation in
that real opcode/switch frontend reproduces the target exactly: 565/565 bytes,
517/517 non-relocation bytes and 64/64 paired EBP operands.  This placement is
not size-only filler.  Four- and twelve-byte controls at the same frontend stay
at 509/517; moving the same eight bytes to the camera-mode phase gives 507/517,
and an outer lexical placement gives 483/517.  Removing the independent
TH08-lineage `Float3` lifetime moves the later allocation family twelve bytes
shallow and falls to 475/517.  Preserve the ancestral direct-switch CFG, signed
object mode byte, function-scope VM owner, and opcode-phase boundary together.

### SceneSelect private zero-diff and policy-clean queue barrier (2026-09-03)

`SceneSelectControllerView::UpdateSceneSelect @ 0x00447D00` now has a private
stock-VC7.1 authored-body oracle with **zero comparable-byte difference**:
16,066/16,066 authored bytes, all 3,637 target mnemonics, and all 1,115 observed
EBP operands agree.  This is not a padding-only win.  Re-auditing the old
13,848/13,986 best recovered several original source surfaces:

- Remove the artificial `initialGroupValue`, `initialGroupCursor`,
  `initialGroupIndex`, and `initialSceneCursor` locals.  Direct member/index
  expressions turn their target homes into the correct compiler temporaries.
- Produce the selected-score flags pointer through an inline value producer;
  this moves the pointer from the shallow lane to target deep home `-0x39C`.
- Pass the `FindHighestUnlockedSceneGroup()+2` ternary as the argument of an
  inline `SetCount` surface.  This moves `tv488` from the deep lane into the
  shallow case-0 lane and restores the hidden receiver rank.
- Use the same setter-argument source surface for each `sceneCount`, and use a
  single `SceneSelectCreateIndexedVm(view,index)` inline frontend for the three
  initial scene VMs, the `0x4C+index` VM, and the three new-group VMs.  These
  recover the target CreateVm sret/index interleaving without named-result
  storage.
- Reset the state timer through a view/lvalue-owned receiver, not a pointer
  parameter, and spell loaded-scene queue Front as a member/lvalue producer.

The remaining obstacle is **policy**, not body matching.  The zero-diff private
source still contains diagnostic 4+16-byte fields that together model the
target's unreferenced 20-byte queue interval, so it must not be promoted.
Replacing those fields with real queue operations gives a much stronger clean
model.  Four independently proven 4-byte `SceneValueQueue::Pop()` caller phases
plus the real timer phase and separate late queue scalar/helper ownership keep
the target `0x3DC` frame and all 3,637 mnemonics.  Instruction-index stack
crosswalks show 1,036/1,115 EBP operands exact.  The entire residual is one
queue allocation boundary: target has a 20-byte hole at `-0xB8..-0xA5` and a
4-byte hole at `-0xE4..-0xE1`; the best clean source has a 16-byte hole at
`-0xB8..-0xA9`, the correct timer hole at `-0xE4`, and one extra natural dword
at `-0x4C`.  Every shallow home `-0x48..-0x04` is already exact.

Do not repeat the now-bounded queue searches.  Five Pop phases merely move the
extra dword into the wrong allocation class; grouping four/five Pops into one
inline cluster is worse; direct `Size()` is byte-identical while a copied
exact-sibling Size phase grows the frame; queue variable/type-name sweeps are
insensitive; moving the 92-byte queue record into branch scope grows the frame;
splitting it into 23 scalars or three logical records regresses badly; wrapping
queue+shallow in one owner removes the `-0x4C` hole but shifts the complete
shallow block by one dword; timer `Set(0)`, pointer/reference producers, and
initial 0x10 phase parameter/reference/view spellings do not move the final
boundary.  A 2026-09-05 `/FAsc` audit sharpened that description: the clean
92-byte `queueLocals` aggregate occupies `EBP-0xA8..-0x4D` and the 72-byte
`shallow` aggregate occupies `EBP-0x48..-0x01`, so `-0x4C..-0x49` is not a
source variable at all; it is a four-byte hole between two real allocation
classes.  A tempting semantic merge moved the already-live post-drain
`loadedGroupDrainedSize` into `queueLocals`, growing it to 96 bytes and reducing
the encoded body from 16,075 to 16,069 bytes.  Do **not** treat that smaller
extent as progress: an instruction-index audit still has all 3,637 mnemonics
but the EBP score collapses from 1,036/1,115 to 142/1,115, the frame shrinks
from target `0x3DC` to `0x3D8`, and the complete hidden-`this`/deep lane moves
one dword shallow.  A direct inline count-return producer is identical at
16,069; a named local-return producer regresses to 16,084; the independently
exact four-byte queue-Size phase also regresses to 16,084.  The 96-byte merge is
therefore a bounded **negative** oracle.  Preserve the 92-byte queue aggregate
and explain relocation of the compiler hole without disturbing the already
correct deep lane; do not reintroduce a dummy dword.
### Bullet update: repeated Deactivate phases close the 16-byte interval (2026-09-06)

`PhotoBulletManager::Update @ 0x00405120` is now exact for all 1,835
authored bytes.  The old exact-sized source left a target-only 16-byte interval
before the deepest receiver class.  Putting one 0x10 reservation in the
`PhotoBulletIsOutsidePlayfield` helper improves 1,684/1,715 comparable bytes to
1,704/1,715, but it places the interval on the wrong side of the three argument
temporaries for sprite width, sprite height, and `&bullet->position`.  The
target wants those three at `EBP-0xB0/-0xB4/-0xB8`, then the unreferenced
`-0xBC..-0xC8` interval, then outer `this @ -0xCC`.

The accepted source uses one shared force-inlined Deactivate frontend at the two
real post-playfield call sites.  Each call owns eight bytes.  This is not an
arbitrary 8+8 split: exact `PhotoBulletManager::ClearCapturedBullets`
independently proves the same `PhotoBullet::Deactivate()` frontend owns an
eight-byte allocation phase.  Reusing it twice in Update moves only the late
compiler class and emits 1,715/1,715 comparable bytes.  The configured
`photo-bullet-manager-update` unit replays all 30 relocations and all
1,835/1,835 bytes exactly.

Because `BulletManager.cpp` is shared, the insertion was cold-replayed against
all 33 pre-existing exact units.  Thirty-one remained directly exact;
`SpawnSingleBullet` and `AdvanceTransformProgram` changed only three
compiler-private `$L` names.  Their complete 2,169/2,563-byte compare extents
were structurally zero-diff with every relocation destination unchanged before
refreshing those manifest symbol names.

### SceneSelect stock VC7.1 exact closure (2026-09-05)

The former SceneSelect policy barrier is closed.  The private 16,066-byte
zero-difference oracle was correct about the body but wrong about the source
owner of its unreferenced queue interval: the diagnostic 4+16-byte fields are
not needed.  Likewise, the later conclusion that a 92-byte queue aggregate was
required is superseded.  That aggregate forced stock VC7.1 to align the object
at `EBP-0xA8`, leaving the non-target dword at `-0x4C..-0x49`.

The target/source crosswalk instead proves 23 independent, fully live queue
scalar/pointer locals.  They form one gapless four-byte lane immediately below
`SceneSelectShallowLocals @ -0x48..-0x01`, from `loadedGroupSize0 @ -0x4C`
through `groupPreviewDataNegativeFreeValue @ -0xA4`.  Six independent
loaded-scene locals form the later target lane `-0xC0..-0xD4`.  A build-3077
port of TH08's `var_order` frontend was useful only to read the required
ordinary-local rank: with those two lists, the clean source reaches
13,986/13,986 non-relocation bytes and all 1,115 paired EBP operands.

The canonical build does **not** depend on the patched frontend.  Reuse the
collision-free identifier buckets already calibrated by exact
`ResultScreen::Draw`, keeping semantic macro aliases around the 23 queue locals
and six loaded-scene locals.  Unmodified VC7.1 13.10.3077 then emits the same
16,066-byte body.  The configured `scene-select-update` unit replays all 520
COFF relocations and compares 16,066/16,066 bytes exactly.  The accepted source
retains only the previously justified operation-owned Pop/timer/selection/Size
allocation phases; the fake queue head/tail fields are absent.

Do not revive the old aggregate-alignment search.  The useful historical
negative is narrower: an **uncalibrated** 23-scalar decomposition regressed
because stock VC7.1 hash order was wrong.  Once the target rank is known and
mapped through proven buckets, the independent-scalar source is the exact
closure.

### 2026-09-05 PhotoCamera equality temporary chronology

For `UpdatePhotoCamera @ 0x00430AB0`, compare only the 7,271 authored bytes
when reasoning about instructions; the canonical COFF unit is 7,291 because of
the adjacent 20-byte compiler switch table.  The 6,399/6,415 private best has
all 1,565 authored mnemonics.  `/FAsc` plus instruction-index pairing proves
the target deep temp order is `-0x260`, equality RHS #1 `-0x264`, `-0x268`,
`-0x26C`, equality RHS #2 `-0x270`, then `-0x274`; the direct source instead
allocates the two RHS values at shallow `-0x11C/-0x124` while every surrounding
deep home matches.  Wrapping an equality in a no-storage force-inline helper
reclassifies its temporary as deep but shifts the preceding deep family four
bytes shallow per wrapped call.  A live `PhotoAnmVmIdValue zeroValue(0)` helper
shows the same behavior, so the effect is not dependent on fake padding.
Branch-local named zero objects, constructor definition placement, sibling TU
definition order, and the already-recorded effect/zero/timer phase grids are
negative.  Future probes should seek a source surface that reclassifies the
existing conversion temporary without introducing another lexical/helper temp.


### AddVm: promote only the real increment receiver (2026-09-06)

`AnmManager::AddVm @ 0x00444D10` is exact for all 236 bytes.
The old source had the correct 71-mnemonic topology but VC7 placed the first
postfix-increment receiver at `EBP-0x08` and the following zero-valued `AnmVmId()`
equality temporary at `-0x04`; target uses the opposite physical order.  Do not
rewrite the equality or materialize both values: a live two-field aggregate
shrinks the direct compare to 231 bytes, while a separate bool helper grows it
to 241.  Instead name only the real first receiver:
`AnmVmIdStorage *incrementReceiver = &this->nextVmId;` followed by
`(*incrementReceiver)++`.  The named pointer takes target `-0x04`, the untouched
compiler `AnmVmId()` temporary naturally falls to `-0x08`, and the second postfix
increment stays at its already-correct home.  Stock VC7.1 then replays 236/236
bytes with no relocations.  A cold rebuild preserves every one of the thirteen
pre-existing exact lifecycle units.

SEM-445 keeps the same stack homes with the constructor-free unsigned
storage on AnmManager and AnmVm. A value-taking AnmVmId constructor emits
242 bytes and adds a local copy between the counter and the caller's
return slot. The existing four-byte representation copy preserves all
236 bytes and the normal x86 return ABI.

### PhotoStage Update: current-entry interrupt phase closes the final allocation lane (2026-09-06)

`PhotoStage::Update @ 0x0042AD60` is canonical exact for all 5,309 authored bytes and all 130 relocations. The former zero-diff getter probe had the right allocation location but the wrong owner. The accepted source uses one real current-entry interrupt frontend: a source-local force-inlined helper takes `PhotoStage *state` and `i32 &entryIndex`, computes `entryIndex = GetPhotoStageCamera()->GetPhotoIndex() - 1`, and immediately interrupts `state->slots[0].entryVms[entryIndex]`. The reference aliases the existing live outer index and introduces no replacement value.

Two exact `UpdatePhotoResultScreen` frontends provide independent provenance. `ResultPhotoInterruptCurrentPhase` owns an eight-byte current-photo VM-interrupt phase, while `ResultPhotoInterruptPreviousPhase` proves that an owner pointer, cursor getter, indexed VM lookup, and interrupt can share one semantic allocation phase. PhotoStage controls locate the boundary precisely: an index-only helper using `g_PhotoStage` is one byte short because its absolute global load is shorter than target `mov eax,[ebp-this]`; a state-plus-already-computed-index helper restores the 5,309-byte extent but leaves only the getter result temporary two bytes wrong at 4,787/4,789. Putting the assignment in the call argument is identical. VM-id member and nested-game-camera getter frontends regress the allocation lane to 4,576/4,789.

Cold stock-VC7.1 build 3077 now replays 4,789/4,789 comparable bytes, all 413 paired EBP operands, and all 130 relocation destinations. `PhotoStage::OnUpdate`, `SavePhoto`, `InitializePhotoStageDisplayVm`, and `CapturePhotoPixels` remain exact from the same rebuilt translation unit.


### Hard-lane compiler-class boundaries: Camera, WinMain, Enemy ctor, CreateVm (2026-09-06)

> **Superseded for CreateVm:** the diagnostic residual described below is closed by the exact class-specific allocation-owner frontend recorded later in this document.

Do not score a small byte residual by size alone. Current source-labelled crosswalks distinguish four different allocation barriers. `UpdatePhotoCamera` is a compiler-temp class-insertion problem: helper-local live zero values can enter the deep class but neither identifier buckets nor fixed-total effect/timer redistribution place them at the two target holes. `WinMain` is a one-dword boundary between an already-exact `$T` family and three lifecycle `tv` merge results. The enemy-manager constructor is a uniform 0x28 phase before its sixteen-timeline generated-construction loop. The three CreateVm factories independently repeat a 0x14 `new AnmVm` construction-result phase while their real owner and allocation/EH temporaries remain exact.

For the CreateVm trio, a tagged derived constructor is a particularly useful diagnostic: it moves `this` and the constructor merge result to the exact target homes and produces the exact `0x4C` frame, proving both phase size and class, but the derived new-expression necessarily reloads the allocation pointer after the base constructor and grows each function by three bytes. Conversely, a plain 0x14 caller scope keeps the 47-instruction topology/target extent but moves the two allocation `$T` homes instead of the deep pair. These complementary controls show why a generic `compilerStorage[0x14]` is not an acceptable closure even though three targets independently establish that a construction-result phase exists.

### PhotoCamera Initialize: four one-argument InitializeVm phases restore the 0xEC frame (2026-09-06)

`PhotoCameraState::Initialize @ 0x004307D0` is canonical exact for all 733 authored bytes and all 21 relocations.  The natural source already had the complete initialization semantics but allocated only a `0x3C` frame; the target uses `0xEC`.  The difference is not one anonymous `0xB0` reservation.  The function contains four real `InitializeVm(&viewfinderVms[i], 0x24)` operations, and exact `PhotoItemManagerView::Spawn` plus `PhotoBulletManagerView::SpawnSingleBullet` independently establish a `0x2C` allocation phase owned by that same `InitializeVm` frontend.

The ABI shape is part of the proof.  A force-inlined frontend with only the live `AnmVm *` parameter, while reading `g_PhotoStageStateForPlayer->anm` and fixed script `0x24` inside the helper, retains exactly `0x2C` per call.  Four uses produce target `0x3C + 4*0x2C = 0xEC` and a 733-byte structural zero-diff body.  By contrast, two/three-argument free helpers retain an extra dword per inline phase (`0x30` each), producing frames `0x6C/0x9C/0xCC/0xFC` across one through four calls; no-argument member helpers let VC7 discard the unused phase and fall back to the natural `0x3C` frame.  This bounded matrix rules out treating `0xB0` as generic padding and pins both the repeated operation and the required one-parameter source surface.

The canonical unit replays 649/649 non-relocation bytes and all 21 relocations: two `CreateVm`, four `InitializeVm`, four `SetSprite`, and the expected photo globals.  Rebuilding `PhotoGame.cpp` preserves all 22 configured exact units.  `UpdateMainState` and `Update` change only compiler-private `$L` names at unchanged relocation offsets/targets and switch-table bytes, so their manifests are refreshed without any target-address change.


### PhotoStage display Build: postfix pointer values close the hidden-receiver lane (2026-09-06)

The earlier `PhotoStageDisplayView::Build @ 0x0042C5C0` hidden-receiver barrier is superseded. The semantic body was already complete, but the old source-local pointer producer named an `AnmVm *displayVm` at every inline call site. VC7.1 therefore allocated all 92 named pointer homes before hidden `this`: the pointer addresses themselves matched target, but `this` fell to `EBP-0x2B4` instead of target `-0x140`, leaving 7,245/7,288 comparable bytes. Direct pointer expressions removed the 92 homes entirely. Conditional pointer expressions proved the missing compiler class by turning the spills into `tv` values after `this`, but `/Od` retained both conditional arms and bloated the body; reference, identity, template, inline-policy, and member/free-owner controls do not preserve both topology and class.

The closing source uses the real counter side effect directly in the indexed lvalue: `&g_PhotoStage->displayVms[displayVmCount++]`. No extra pointer local is introduced. VC7.1 now emits the target `compute pointer -> spill -> reload -> call` sequence at every emission while classifying all 92 spill values as compiler `tv` homes. The resulting physical order is exactly `this @ EBP-0x140`, then the 92 pointer homes at `-0x144..-0x2B0`. The final hand-written emission must use the same postfix-index source shape; converting only the macro call sites leaves four comparable bytes wrong.

The remaining `0x108` shallow-to-hidden-`this` interval is not licensed by Build alone. Exact `PhotoFrontManager::Initialize` independently repeats the same target boundary and already binds it to the first real direct `InitializeVm` frontend. Build adds an important VC7.1 allocation-class refinement: one monolithic `0x108` class, a `0x104` class, `0x100`, and `0xFC` controls all preserve the 8,560-byte extent but retain the wrong receiver/value ordering. Splitting the proven interval into `0x100` plus one four-byte class immediately before the first real display emission yields the exact target class ordering without changing emitted semantics. This is a compiler-phase reproduction backed by the independent FrontInf target, not a general license for frame padding.

The canonical `photo-stage-display-build` unit replays all 8,560 authored bytes, 7,288/7,288 non-relocation comparable bytes, all 2,234 target mnemonics, and all 318 relocations. A cold replay from the same rebuilt `PhotoStage.obj` keeps `photo-stage-update`, `photo-stage-update-callback`, `photo-stage-save-photo`, `photo-stage-display-vm`, and `photo-stage-capture-pixels` exact.

### WinMain lifecycle publication phase (2026-09-06)

`WinMain @ 0x00420240` is canonical exact for 1,326 authored bytes and all 134 relocations. The last residual was not a missing fifth explicit local: TH08 ancestry has the same four function-scope locals, and all six compiler `$T` homes associated with allocation/delete operands were already target-exact. Only three VC7 lifecycle merge results were one dword shallow: `new AnmManager`, the later `delete g_AnmManager`, and `delete g_Supervisor.midiOutput`.

The closing source shape attaches the target's single four-byte compiler phase to the smallest real ownership frontier, `new AnmManager -> g_AnmManager` publication. `MainPublishAnmManagerPhase` is a force-inlined identity over the live newly constructed pointer; it changes no runtime operation or relocation destination. No phase stays at 782/790 comparable bytes and leaves the merge family one dword shallow; eight bytes keeps the 1,326-byte extent but moves the same family one dword too deep and is again 782/790; function-scope four bytes falls to 749/790. A placement-new tag frontend is byte-identical to the no-phase source.

Rebuilding `Main.obj` leaves 46 pre-existing units directly exact. `main-update-scene-state` changes only compiler-private `$L`/`$failure$` names: its 1,026-byte body-plus-tables remains 842/842 structurally exact, and all 46 relocation offsets/types resolve to the same destinations before the manifest-only label refresh. With `main-winmain`, all 48 configured `Main.obj` units replay exact.

### Enemy manager constructor: timeline-owned 0x28 construction phase (2026-09-06)

`PhotoEnemyManager::PhotoEnemyManager @ 0x00414B90` is now canonical
exact for all 1,196 authored bytes and all eleven relocations.  The previous
natural source already had the exact 269-mnemonic topology and 1,119/1,152
comparable bytes.  A source-labelled stack-home audit isolated all 32 residual
EBP references to seven deep homes, each exactly `0x28` shallow: the generated
sixteen-entry `PhotoEnemyTimeline` construction-loop `(base,stride,count)`
family, three later timer-assignment receiver temporaries, and outer `this`.
All 95 shallow EBP references were already exact.

The closing source puts the compiler phase on the real timeline constructor
frontend, not in the manager body. `EnemyTimelineConstructorEmission.inl`
contains the existing VC7.1 phase and is now included in both builds.
`PhotoEnemyTimeline` contains its real
`ZunTimer` member, and stock VC7.1 shares one `compilerStorage[0x28]` allocation
phase while generating the sixteen-member construction loop.  This moves only
the seven deep homes to their target addresses and leaves the emitted operation
sequence unchanged.  The size is target-strict: `0x24` leaves the same 32
references one dword shallow at 1,119/1,152, while `0x2C` leaves the same family
one dword deep at 1,119/1,152.  An explicit empty timeline constructor is a
byte-identical negative control.  These controls bind the reservation to the
generated timeline-construction frontier rather than licensing generic frame
padding.

Four natural forms give the same result: the synthesized timeline
constructor, `timer()`, `timer(ZunTimer())`, and value-initializing the
`timelines` array with an empty element constructor. They preserve the
1,196-byte extent but reserve `0x48` rather than the target's `0x70` bytes
after EH setup and match only 1,163 bytes. The emission adapter remains.
See `.analysis/enemy-timeline-emission/{natural-constructor,value-init-trial}.log`.

A cold rebuild of `EnemyManagerUpdate.obj` replays all 22 configured units
exactly.  Adding the inline constructor renumbers only compiler-private labels
inside `PhotoEnemyTimeline::Run`; its complete 882-byte body-plus-switch-
table comparison remains 734/734 structurally exact and every relocation
solves to the same target destination before the manifest-only label refresh.

### UpdatePhotoCamera: move the eight-byte phase to the first deep value producer (2026-09-06)

`UpdatePhotoCamera @ 0x00430AB0` is canonical exact for 7,271 authored bytes.
The VC7.1 function symbol also owns the adjacent 20-byte five-entry switch
table, so the canonical unit compares 7,291 bytes while crediting only the
authored body. All 1,565 authored mnemonics and all 219 body/table relocations
replay exactly.

The old 6,399/6,415 best had the correct semantics but the wrong allocation
chronology. Its two `PhotoAnmVmIdValue(0)` equality RHS objects were allocated
in a shallow class. Exact `PhotoPlayer::UpdateMainState` provides the
positive sibling oracle: a pointer `IsZero` frontend can place that same
by-value zero object into the deep class while leaving the following `CreateVm`
structure-return home shallow. Applying that frontend to both camera branches
does exactly that, but also reveals that the historical effect-start
`compilerStorage[8]` phase was attached too late. With the late effect phase
removed, every deep/inline home from the first tracking expression through
outer `camera` is uniformly eight bytes shallow.

A fresh `/FAsc` chronology identifies the first member of that family: the real
tracking vector difference
`g_PhotoRuntime->enemies[0]->position - g_PhotoGame->playerPosition`. The
accepted source wraps only this value production in a force-inlined
`PhotoCameraTrackingDifference` and gives that real producer the eight-byte
compiler phase. It does not wrap the whole assignment and it does not add a
second phase. A zero-storage producer is byte-identical to the phase-free
source; a whole-assignment frontend rotates the outer `Float3` return family
and is a negative control. Phase size is strict: 4 and 12 bytes each reproduce
only 5,976/6,415 comparable bytes, while 8 bytes gives 6,415/6,415. Direct
effect-VM invocation and the original class-inline converting constructor are
structurally exact, proving the former effect wrapper and constructor-placement
experiments are not part of the closure. The independently established
`modeTimer` reset keeps its separate `0x2C` phase.

The reusable rule is: **equal reservation size is not ownership evidence**.
When an entire compiler-home family is uniformly displaced, locate the first
real source expression that creates that family and test the phase there. A
later operation can accidentally repair downstream homes while leaving earlier
temps wrong, producing a deceptively high structural score.

After integration, nine existing `PhotoCamera.cpp` units replay directly exact.
`UpdateViewfinder` changes only nine compiler-private `$L` names; its complete
1,091-byte body-plus-switch-table audit remains 899/899 structurally exact and
every relocation resolves to the same target before the manifest-only label
refresh.

### CreateVm allocation-owner frontend closes the repeated phase (2026-09-06)

`AnmLoaded::CreateVm @ 0x00444EF0`, `AnmLoaded::CreateVmAtScreen @ 0x00444FA0`, and `CreateVmAtWorld @ 0x00445060` are canonical exact for 161/180/169 authored bytes. All three retain the ordinary scalar-new topology: global `operator new`, exact `AnmVm::AnmVm @ 0x00401EB0`, constructor-failure EH cleanup, the real `vm` owner, and the original initialization/publication calls.

The closing source attaches the compiler phase to the allocation frontend itself. `AnmVm` owns a class-specific `__forceinline operator new(size_t)` with target-attested `compilerStorage[0x14]` and a direct forward to global `::operator new(size)`. Stock VC7.1 inlines that frontend into each ordinary `new AnmVm`, so the operator-new relocation and EH topology stay native while only the deep hidden-`this` / constructor-result class moves to the target homes. The repo has exactly three scalar `new AnmVm` call sites, and all three independently require the same phase.

The width and owner are bounded, not guessed. A no-storage class allocator leaves the deep family 0x14 shallow; `0x10` leaves every residual displacement one dword shallow, while `0x18` moves the same family one dword deep. Caller-scope `0x14` moves the allocation `$T` homes instead. A tagged derived constructor reaches the right class/frame but inserts a non-target three-byte allocation-pointer reload. A helper that itself contains `new AnmVm` is not inlined under `/Od /Ob1`. This is an allocation-owner frontend oracle, not permission for generic function-scope storage.


### Background stage-VM allocation frontend closes LoadStageDataInner (2026-09-06)

`Background::LoadStageDataInner @ 0x00402C80` is canonical exact for 523 authored bytes and all sixteen relocations. The closing source is not the earlier size-only 0x2C scope probe. Three source-shape constraints must coincide: serialized object/script offsets are formed as integer offset plus the stage-data base, the real `stageVmAllocationSize` uses the target-proven `volumeScaleLocal00` backing bucket, and only the real raw stage-VM pool allocation is routed through `BackgroundAllocateStageVms`.

The allocation frontend is a source-local force-inline wrapper around `malloc(size)` with the independently observed `0x2C` compiler phase. In the target that lane is instruction-unreferenced but moves the hidden receiver while leaving the five real shallow loader locals fixed. Width controls at 0x28 and 0x30 miss the target; moving the phase to InitializeVm grows the function to 545 bytes, and member/free allocator-owner probes remain 404/459 comparable bytes. Keep this rule attached to the stage-VM allocation operation. It does not license arbitrary function-scope storage or generic padding.

### LoadBestShotForScene scalar-rank and pixel-allocation closure (2026-09-07)

`SceneSaveDataView::LoadBestShotForScene @ 0x00435E90` is canonical exact for all 1,034 authored bytes and sixteen relocations. The old 886/970 source had the right file/decompression/checksum semantics but hid `recordIndex` inside a fully live `0x110` aggregate. Target disassembly instead preserves `recordIndex * 0x78` in ESI across the pixel allocator and uses that same scaled index for the post-call `pixelData` store.

The closing source restores the real allocation chronology rather than forcing ESI. Keep only `path[260]` and `input` together in a semantic `SceneBestShotIoLocals` pair; keep `recordIndex` and `fileSize` as genuine scalars. Map those real locals through the target-proven stock-VC7.1 identifier buckets, and preserve `width * height * componentCount`. VC7.1 then naturally evaluates the destination stride before `_malloc`, assigns it to ESI, and reuses ESI after the call. The final deep-home class belongs only to the real pixel allocator: `SceneBestShotPixelAlloc(size)` is a force-inlined wrapper around `malloc(size)` with an eight-byte compiler phase.

The width is target-strict on the final exact source. Fresh 2026-09-07 controls changing only that helper to 0, 4, or 12 bytes all replay 933/970 comparable bytes; eight bytes alone replays 970/970 and all sixteen relocation destinations. A no-phase standalone ranked control reaches 966/970 before the final allocation-class correction, while the old monolithic aggregate is substantially worse. This is a scalar-rank plus operation-owned allocation-phase rule, not a license to reserve arbitrary storage or explicitly force ESI.

### 2026-09-07 authored-boundary re-audit

Do not treat the current authored denominator as a by-product of disassembler
function discovery.  A fresh tracking/raw-text audit found twelve owner-empty
functions below the last canonical authored body. `0x00401BE0` is the MSVC
`vector_constructor_iterator` helper and remains compiler-owned.  The other
eleven are ZUN-authored and are now counted: `DispatchShotInstruction @
0x00412670`, `Enemy::UpdateMovement @ 0x00412970`, extended-ECL table entries
1/2/3/4/10/14/17 at `0x00413410/0x004134A0/0x00413620/0x00413750/
0x00413DF0/0x00414090/0x00414290`, and the ScoreData lifecycle pair at
`0x004354B0/0x00435580`.  The 22-entry `g_Th095ExInsn @ 0x004A4270` table,
neighboring exact callback units, direct call edges, and existing semantic
reconstructions independently establish those callback/function owners; they
were a tracking omission, not newly invented source.

The upper authored boundary was independently rechecked rather than inferred
from Ghidra/IDA naming.  `Lzss::FindNextNode @ 0x00456950` remains the last
hand-authored function.  Raw `.text` bytes from `0x0045698F` through
`0x004583CF` are a roughly 6.6 KiB compiler/data-table region: scans find no
`push ebp; mov ebp,esp`, `push esi; mov esi,ecx`, hotpatch, or common saved-GPR
function prologues.  At `0x004583D0` the next discovered entries are consecutive
DINPUT8/DSOUND/D3D8 import thunks followed by the dense CRT/compiler-helper
region.  Thus the denominator expansion is the eleven internal omissions above,
not an unbounded extension into the runtime tail.

### Extended-ECL effect callbacks: early-return finder and fastcall tail phase (2026-09-07)

`Callback10/14/17 @ 0x00413DF0/0x00414090/0x00414290` are now canonical exact for 404 authored bytes each. The natural semantic probe was 386 bytes and used the wrong finder tail: after the linked-list scan it tested `cursor == NULL` before publishing a null effect. The target instead publishes a matching node and exits the inline finder immediately; only loop exhaustion reaches an unconditional null publication. That change removes exactly the target-absent `cmp/jne` pair and gives all 108 target mnemonics.

The remaining allocation residual is unusually clean. With one fully-live `0x50` `{ExtendedPhotoEffectArgs, effect, spawnId}` record, every local home through finder `cursor @ EBP-0x74` is already exact. Only the callback fastcall argument homes are shallow: source `enemy/instruction @ -0x78/-0x7C`, target `-0xA4/-0xA8`. Bind the target-observed tail class to the final real `effect->flags &= ~2U` publication as an inline member frontend. `compilerStorage[0x2C]` changes no runtime instruction but moves only those two outer homes; widths `0x28` and `0x30` leave the same seven EBP references exactly one dword shallow/deep. All three targets then replay 380/380 non-relocation bytes plus six relocation destinations. Treat this as a repeated operation-owned compiler phase, not permission for function-scope padding.

### 2026-09-07 authored-boundary independent second pass

Do not treat the 1,830 Ghidra candidates as either an authored denominator or a
complete function inventory.  The current authored boundary was rechecked from
the attested PE and canonical relocation graph without using Ghidra names as
proof.  Raw decoding of all 697 authored bodies finds no external immediate
`CALL`/`JMP` destination that is absent from `functions.csv`.  A separate scan
of aligned pointers in `.rdata`, `.data`, and `.data1` finds only nine pointers
into the authored address range that are not function starts; all nine are
inside already-exact functions and are SEH/internal labels.  Finally, the
8,989 bytes not covered by function extents inside `0x00401000..0x0045698E`
are alignment or compiler tables: every gap of at least sixteen bytes begins
with a switch/jump table whose code pointers lead back into the preceding
known function, with any remainder consisting of lookup bytes or `INT3`.

The tail boundary is independently data-proven.  `Lzss::FindNextNode` ends at
`0x0045698E`; after one `INT3`, the DirectInput `DIOBJECTDATAFORMAT` backing
arrays occupy the next 6,720 bytes.  `c_dfDIJoystick2 @ 0x00497EEC` has
`rgodf=0x00456990`, `dwNumObjs=164`, and `dwObjSize=16`; immediately after it,
`c_dfDIKeyboard @ 0x004980F4` has `rgodf=0x004573D0`, `dwNumObjs=256`, and
`dwObjSize=16`.  They end exactly at `0x004583CF`, immediately before the first
import thunk.  These independent call, pointer, gap, and tail checks found no
additional authored function, so the independently audited authored set remains 697 rather
than being accepted merely because an old ledger said so.

The same audit fixed several false candidates.  Pinned `d3dx8.lib` COFF bodies
reproduce `D3DXMatrixLookAtLH`, `D3DXMatrixPerspectiveFovLH`, and the five
surface/texture helpers used by exact ANM/Main code.  Pinned `libcmt.lib`
reproduces the anonymous x87/CRT entries used by exact units.  Most notably,
Ghidra's provisional `FUN_004865c0` extent of 24,330 bytes is impossible: the
pinned `_floor` body is 64 bytes at `0x004865C0`, and a second, Ghidra-missed
`__floor_pentium4` function begins at `0x00486600` and spans 225 bytes.  Both
structurally match the target outside their relocation fields.  This is a
concrete example of why function discovery remains provisional even when the
authored boundary itself is stable.

ReplayBrowser had one misleading reconstruction-only symbol in this runtime
region.  `PrepareReplayDirectory` never had a definition; its match manifest
manually solved it to `0x00485F6D`.  Pinned `mkdir.obj` proves that address is
CRT `__mkdir` (32/32 non-relocation bytes plus the expected
`CreateDirectoryA`, `GetLastError`, and `__dosmaperr` relocations), so canonical
source now calls `_mkdir` directly and the manifest names `__mkdir`.

### 2026-09-07 extended-ECL bullet callback closure

The four previously reconstructed but non-exact callback-table entries at
`0x00413410/0x004134A0/0x00413620/0x00413750` are now canonical exact for
140/378/293/575 authored bytes.  Together they add 1,386 exact bytes and 41
reviewed relocations, and the complete 22-entry `g_Th095ExInsn` callback table
now has 22/22 exact callback units.

Entry 1 is a useful CFG oracle rather than an allocation-phase case.  The
loaded sprite test is `widthPx @ +0x34`, not `heightPx @ +0x30`.  Target VC7.1
requires the skip spelling
`if (bullet->state == 0 || bullet->vm.loadedSprite->widthPx < 64.0f) continue;`.
That naturally emits the shared false block `JE -> TEST AH,5 -> JP spawn -> JMP
loop`.  The seemingly equivalent positive compound condition emits only 138
bytes and bypasses the target's shared continue block.  The target local homes
also require semantic pointer name `index` and loop counter name `bullet`,
placing them at `EBP-0x04/-0x08`.

Entries 2 and 3 establish a repeated operation-owned phase: the real bullet
`InitializeVm` frontend owns exactly `0x2C` bytes while selecting shifted or
direct bullet-script banks.  The two Background VM interrupt publications are
kept in separate source-local inline helpers, which restores the target
call-site/home chronology without changing runtime semantics.

Entry 4 reuses the shifted initialization path and then executes the bullet VM.
Its former 16-byte residual was solely a four-home permutation in the final
interpolation setup.  `/FAsc` identified `interpolationMode`, `vm`, and the two
compiler `$T` values created by timer initialization/end-timer publication.
Ordinary identifier-bucket changes and an 8-byte aggregate cannot move the real
values past those `$T`s.  A source-local force-inline helper whose parameters
are ordered `(AnmVm *vm, i32 interpolationMode)` does: target homes become
`$T/$T/vm/interpolation @ -0x3C/-0x40/-0x48/-0x44`, yielding 519/519
non-relocation bytes.  Reversing the parameter order fails, so the closure is
allocation-chronology evidence, not arbitrary helper wrapping.

### 2026-09-07 high-ECL shot dispatcher exact

`EclRunHigh::DispatchShotInstruction @ 0x00412670` is now canonical exact for
all 756 bytes and fifteen relocations.  The final one-byte historical residual
was not an intrinsic x87 limitation.  The target-specific source must keep the
TH08-ancestral nested early-return shape:

```
if (minimumPlayerDistanceSquared > 0.0f) {
    if (distanceSquared < minimumPlayerDistanceSquared)
        return;
}
```

Combined with the TH095 target-local Enemy overlay (`worldPosition +0x28F4`,
`shootOffset +0x2924`, descriptor `+0x298C`, minimum distance `+0x2C4C`, player
position `+0x1E30`), pinned VC7.1 naturally leaves the accumulated squared
distance in x87 and emits `FCOMP dword ptr [enemy+0x2C4C]`.  No inline assembly
or opcode injection is required.  The Ghidra-simplified positive body gate and
its De Morgan equivalents compile to 755 bytes; empty-arm/goto variants compile
to 758.  The nested source is therefore a useful target-strict CFG oracle and
supersedes the older statement that the memory-form compare could not be
recovered from portable C++.

### 2026-09-07 enemy movement body plus switch table exact

`Enemy::UpdateMovement @ 0x00412970` is canonical exact for 1,695 authored
bytes. Its canonical comparison extent is 1,719 bytes because the target places
a six-entry 24-byte compiler switch table immediately after the authored body at
`0x0041300F..0x00413026`; the next function begins at `0x00413030`. All 1,607
non-relocation bytes and all 28 relocations, including the six table entries,
replay exactly.

This supersedes the older conclusion that the TH08-ancestral `Float3 legacyWork`
was unacceptable inert padding. The direct TH08 source for its movement
function contains exactly this otherwise-unused 12-byte local inside the ORBIT
case before `Float3 polarVelocity`. Restoring it in the isolated TH095 movement
ABI TU fixes the target allocation chronology; omitting it preserves the
1,695-byte authored extent but shifts the movement homes. The 24 bytes that
previously looked like extra function code are the switch table, not runtime
work generated by `legacyWork`. The reusable rule is narrow: an unused local
with direct source-lineage evidence may be authored source; this does not
license invented padding locals.

### 2026-09-07: immediate-pointer boundary audit and corrected credit

See `docs/BOUNDARY_AUDIT.md` and `scripts/audit-authored-boundary.py`. This
follow-up supersedes the earlier prose-only completeness inference and gap
count. Forty-nine additional compiler EH handlers are now inventoried, with
57 local COFF template/reference checks. They are exclusions, not authored
promotions. The 72 cleanup action addresses were intentionally left as review
leads until their own associative COFF extents and relocation provenance could
be replayed; the 2026-09-08 closure below supersedes that temporary state.

Main now names the correct SDK `c_dfDIJoystick2`. Four ANM tables remain fully
compared through `compare_size` but no longer receive authored credit, while
best-shot reset now credits its complete return instruction. Current credit
is 693/697 functions and 333,284/339,148 bytes. No hard residual was promoted.
Ninety-three units across Main, ResultScreen, AnmManager, and Controller were
cold-built and replayed exactly. Compiler-local label renames were accepted
only after unchanged full bytes, offsets, relocation types, and target
destinations were proved.

### 2026-09-08: associative EH cleanup replay and Chain source-shape correction

A canonical parent function can be byte-exact while compiler-owned unwind code
from its associative COMDAT is still wrong. `scripts/audit-eh-cleanups.py` now
checks that layer explicitly. It obtains each FuncInfo action target from the
attested executable, derives its size from compiler-local function symbols in
the parent's associative `.text$x`, requires the parent match unit to replay
exact, and resolves action relocations only through handler-relative symbols or
pre-existing canonical manifest anchors. It never solves a relocation by
reading the target field being compared. The current graph is 72 unique actions,
81 parent/action references, 57 canonical parent units, and **81/81
provenance-exact action replays**.

The sole initial failure was useful compiler evidence.
`Chain::ReleaseSingleChain @ 0x00418F00` had a convenience
`ChainReleaseSnapshotLocals { ChainElem head; ChainElem *cursor; }`. Its complete
381-byte parent body and thirteen relocations were exact, but cleanup
`0x004935D0` referenced the compiler-emitted aggregate destructor. TH08's exact
source instead declares `ChainElem releaseSnapshotHead`, `current`,
`releaseSnapshotCursor`, and `nextSnapshotEntry` separately. A direct TH095
probe keeps all 381 bytes/instructions and all thirteen relocation positions but
initially permutes only the cursor/head stack homes. Mapping the real cursor to
the established stock-VC7.1 backing bucket `jLocal00` restores every EBP
displacement and makes the cleanup's REL32 point directly to
`ChainElem::~ChainElem @ 0x00418970`; the eight-byte action then replays exactly.

Cold rebuilding `Global.cpp` only renumbers compiler-private switch labels in
`chain-run-calc` and `chain-run-draw`. Before refreshing those identities, all
15 changed relocation positions/types/target destinations and complete replayed
bytes were checked unchanged. All fourteen canonical `Global.cpp` units replay
exact from the corrected source. The reusable rule is that aggregate grouping
is not semantically invisible to VC7.1 EH ownership: preserve the actual
destructible local object when FuncInfo/COFF evidence identifies it.

### 2026-09-08: production Chain ABI and global-owner link closure

Function-exact probe declarations are not automatically production-link
compatible. The previous source graph had multiple local Chain declarations:
callers requested `struct ChainElem *` (`PAU`), an int-returning callback, or a
void `RunDrawChain`, while exact `Global.obj` exports `class ChainElem *`
(`PAV`), the enum-returning `/Gr` callback, and int `RunDrawChain`. Two tag
spellings also requested separate decorated names for the same target global.

`src/Chain.hpp` now owns the single production declaration, and `Global.cpp`
owns `DIFFABLE_STATIC(Chain, g_Chain)`. This owner is independently supported by
the target's initializer wrapper at `0x00493F30`, which invokes exact
`Chain::Chain @ 0x004189D0` on `0x004BE3C8`, and its destructor wrapper at
`0x00494210`, which invokes exact `Chain::~Chain @ 0x0041BD20` on the same
storage. TH08's `Global.cpp` uses the same `DIFFABLE_STATIC` source shape.

A complete 88-TU cold rebuild still produces only i386 COFF objects. The real
VC7.1 `/OPT:NOREF` link moves from 515 unique unresolved names / 802 diagnostics
to 508 / 731, with all five obsolete callable Chain names and both struct/class
`g_Chain` names gone. This closes six target addresses: the four public
Chain methods, `RunDrawChain`, and `g_Chain`.

The shared declaration predictably renumbers compiler-private COFF labels.
Across all 696 canonical units, 636 replay without manifest changes and 60
change relocation identities only. Before refreshing 242 ABI/tag references
and 829 compiler-private labels, a cold-object audit proved every complete
compare extent, relocation offset/type, addend-driven replay, and target
destination unchanged. The canonical comparator then passes all 60/60 changed
units, and the independent EH audit remains 81/81 exact. The remaining
`ChainSupervisorView` names target the Supervisor family and are not Chain
aliases.


### GetInput compiler-class exhaustion checkpoint (2026-09-08)

Before the [canonical closure](#getinput-canonical-exact-closure), the
stock-3077 source for `Controller::GetInput @ 0x00419AE0` emitted 2,655 bytes
and 579 instructions with all 212 paired EBP-relative operands exact. The
target is 2,662 bytes / 579 instructions and reserves `EBP-0x120/-0x124` while keeping `inputIndex @ EBP-0x11C`.  Neither
slot is read, written, or address-taken by target instructions.  The Win32 key
block starts in target EDX versus source EAX, the DirectInput key block has a
different register rotation, and the histories re-synchronize by the late
controller/history region.  Do not model this as one global register rotation.

Several broad source classes are now exhaustively negative.  All **720**
permutations of the six real scalar/pointer declarations compile to the same
2,655-byte / 579-instruction / `0x11C` / Win32-EAX family.  Forty-three
different same-bucket semantic identifiers with 212/212 target homes produce
identical complete GetInput bytes.  Across **168** historical target-frame
`0x124` objects, the best stack-home result is only 205/212; across the complete
historical probe corpus there is **no** object with frame deeper than `0x11C`
and 212/212 homes.  Function-scope, branch-scope, and tail-scope unused dwords,
`double`/`__int64`, and aligned eight-byte objects all push the real parameter
home instead of occupying the target trailing class.  They are not acceptable
missing-local explanations.

Translation-unit isolation, emitted seed functions, static-member scope, the
real three-element slot/assignment array declarations, macro ownership, and
stock profile controls (`/G5`, `/G6`, `/G7`, `/GB`, `/Ot`, `/Oi`, `/Ob0`,
`/Ob2`, `/Gy`, `/GF`) leave the canonical function bytes unchanged.  Profiles
that do change coloring (`/O1`, `/O2`, `/Og`, `/Os`, `/ZI`) also destroy target
instruction topology.  The target Rich header independently pins compiler build
3077, so this is not evidence for a different VC7.1 release.

The strongest private source-class oracle is an empty-class member call on the
first key expression.  Value-initializing the temporary makes VC7 emit two
non-target clear instructions and changes branch register phase; a user-provided
empty constructor removes the clear instructions but also loses that phase.
`const&` lifetime-extension variants either materialize non-target references or
fall back to the same wrong phase.  This demonstrates that the residual belongs
to compiler temporary/value ownership, but it does **not** license an empty
class, inert local, compiler patch, or assembly in canonical source.

A complete canonical rescore of the historical `p2-*` corpus tightens that boundary.
Nine optimized-away front-end phase expressions produce a 2,662-byte/579-instruction
object with target register coloring, all 22 solved relocations, and 2,573/2,574
comparable bytes; only `sub esp,0x11C` versus target `0x124` differs. Adding an
eight-byte user-defined return temporary makes the frame exact but moves all seven
`inputIndex` references from target `EBP-0x11C` to `EBP-0x124`, leaving 2,567/2,574
comparable bytes. No historical `p2-*` object is exact. Both source forms are
deliberately inadmissible dead phase/storage diagnostics; retain the natural canonical
source.

A follow-up cross-oracle closes the remaining parameter-declaration escape hatch.
Sixteen ordinary parameter names plus plain, top-level `const`, `register`, `const
register`, and `__w64` spellings were compiled on the same eight-byte UDT diagnostic.
Every object remains 2,662 bytes / 579 instructions, reserves `0x124`, and stores ECX at
`EBP-0x124`; none restores the target seven-use `EBP-0x11C` parameter home. Parameter
renaming or ABI-equivalent qualification therefore cannot compose the target-frame and
phase effects.

A live-use cross does not provide a clean escape. Giving the eight-byte return
object real initialized state and returning one member grows the body to 2,693
bytes. Using the empty object through an inline identity member or a
default-argument `const&` lifetime keeps the 2,662-byte extent, but both remain
at 2,567/2,574 comparable bytes with the same seven `EBP-0x124` parameter
homes. Syntactic use therefore does not move this temporary into the target's
post-parameter allocation class, and the empty forms remain provenance-free.


### GetInput keyboard expression probes

A fresh pinned VC7.1 build reproduces the 2,655-byte body with the same 579
mnemonics and all 212 observed EBP displacements. The target has 2,662 bytes
and reserves a 0x124-byte frame. In the 458 authored functions with a simple
EBP prologue and explicit stack reservation, GetInput is the only one with
eight bytes below its deepest directly referenced EBP slot.

Nine equivalent keyboard expressions and storage forms were compiled in
the same profile. Explicit mask comparison and reversed OR operands return
the baseline topology and frame. An explicit OR assignment emits 2,663
bytes with a changed mnemonic sequence and still reserves 0x11C. A named
one-member keyboard array aggregate reserves 0x120 and moves all 212
paired stack displacements. The other threshold, arithmetic and helper
forms change the instruction count. The source and accepted exact count
stay as recorded. Probe inputs and results are under
`.analysis/controller-get-input/`.

SEM-376 reran the comparison after the DirectInput device owner change.
Both current Controller objects still produce 2,655 bytes, 579 instructions,
22 relocations and a 0x11C-byte frame. A separate instruction-level fixture
compares retail and both normal link layouts with synthetic keyboard API
and controller-dispatch responses. All 1,312 cases agree on the returned
mask, controller-dispatch arguments and the full three-slot input history.
The fixture covers both keyboard APIs, DirectInput reacquisition paths and
repeat-count boundaries. A memory watch on the retail frame covers all 579
instructions across those cases, with no read or write overlapping
`[EBP-0x124, EBP-0x11C)`, including stack accesses not expressed relative to
EBP. See `.analysis/controller-get-input/{verify-published-semantics,retail-stack-tail}.py`.

With the same Controller source and pinned flags, replacing `/Zi` with
`/Z7`, `/Zd` or omitting debug information produces identical GetInput
code and all 22 relocation records. Each reserves 0x11C and emits 2,655
bytes. The no-debug object records the full extent in its function
COMDAT section. The local compile results are under
`build/controller-get-input/debug-profiles/`.

SEM-390 types the Controller globals and keeps all 22 GetInput relocation
destinations. Six additional pinned probes compare explicit keyboard array
addresses, an explicit discard of the Win32 call result, and reversed or
unsigned key masks. All six emit the same 2,655-byte GetInput code and
relocations as the current source. The 0x11C frame and register schedule
remain unchanged. See `.analysis/controller-get-input/canonical-owner/`.

An instruction audit found only two address-taken locals in the retail
body. Both instructions pass the same 256-byte keyboard buffer to the
Win32 and DirectInput keyboard APIs. The deepest referenced slot is the
input index at EBP-0x11C, with seven operands. Five pinned probes tested
an array typedef, bounds-preserving inline adapters for each keyboard API
and their combination, and initializing the HRESULT at the DirectInput
call. Every variant emits 2,655 bytes and reserves 0x11C. The Win32
adapter and the typedef preserve the baseline bytes and relocations.
See `.analysis/controller-get-input/api-boundary/`.

The slot and transition oracle tests seven further VC7.1 source forms.
Taking the indexed slot address, binding a const pointer or reference, and
negating the keyboard-availability bit all emit the baseline bytes. Changing
the slot comparison or reordering the XOR/AND operands alters instructions
within a 2,655-byte body. Computing the transition masks directly with AND
and NOT emits 2,635 bytes. All variants reserve 0x11C. The current linked
builds again agree with retail on all 1,312 input cases. See
`.analysis/controller-get-input/slot-and-mask/`.

VC7.1 can put switch-expression temporaries below the parameter. A switch
on the keyboard backend emits 2,662 bytes and a 0x120-byte frame. Adding a
switch on the DirectInput status emits 2,680 bytes, 584 instructions and
a 0x124-byte frame. Both keep all seven uses of `inputIndex` at EBP-0x11C.
The two-switch body accesses EBP-0x120 once and EBP-0x124 three times.
Retail has 579 instructions and no access to either slot. The five other
condition and comparison variants reserve 0x11C. The two baseline objects
still agree on the 2,655 instruction bytes and all 22 relocations. See
`.analysis/controller-get-input/frame-poller/` for the sources and stack
operands.

Six keyboard frontend probes test whether an inlined input boundary can
explain the extra stack space. A buffer subscript that returns a const
reference and a template that accumulates the key mask both produce the
baseline bytes and relocations. Three value-returning readers allocate a
0x150-byte frame and grow the body to 3,285 bytes. Giving the DirectInput
wrapper a live device-pointer argument reserves 0x120 bytes and moves all
seven input-index references to EBP-0x120. None matches the original
instruction sequence with the original parameter home. The sources and
stack operands are under `.analysis/controller-get-input/keyboard-frontends/`.

A separate backend-boundary probe moves complete keyboard acquisition and
mask updates into force-inlined helpers. Win32 by reference, DirectInput by
reference, and the two together reproduce the current 2,655 bytes and all 22
relocations. Returning the Win32 mask by value grows the body to 2,682 bytes
and reserves 0x120. Calling Win32 through a locally bound typed reference or
pointer emits 2,675 bytes and also reserves 0x120. The target remains 2,662
bytes with a 0x124 frame. These probes preserve the existing production
body. See `.analysis/controller-get-input/backend-boundaries/`.

Seven further probes cover controller dispatch and the input-history tail.
Using conditional expressions for the three controller dispatches reserves
0x124 and keeps all seven input-index operands at EBP-0x11C. It adds nine
live accesses to three merged button values below that slot and grows the
body to 2,749 bytes. The target accesses none of that space. A shared
pressed/released delta also reserves 0x124, but moves the input index and
changes the instruction sequence. The plain bit test emits the baseline
bytes and all 22 relocations. See
`.analysis/controller-get-input/dispatch-and-history/`.

Seven keyboard control-flow probes keep the 0x11C frame. The two
DirectInput failure exits modeled on TH08's `Controller::GetInput`
emit the baseline 2,655 bytes and all 22 relocations. Separating the
backends or skipping disabled polling with a guard jump adds a jump.
Combining both DirectInput failures into one acquisition emits 2,621 bytes.
The existing source remains the closest observed form. See
`.analysis/controller-get-input/keyboard-control-flow/`.

Six probes vary the type of the keyboard ternary result. The three
unsigned 32-bit forms emit the same 2,655 bytes and 22 relocations as the
baseline. The three signed or unsigned 16-bit forms insert a register
extension for each key test and emit 2,797 bytes in 629 instructions.
Every variant reserves 0x11C, so narrowing the mask result leaves the
retail stack gap unexplained. See
`.analysis/controller-get-input/key-result-types/`.

Four further pinned probes change the storage used for keyboard masks.
Representing the high bit as a per-key byte bitfield adds two instructions
per key and emits a 2,760-byte body. A two-byte accumulator with a live
inlined OR operator emits 2,797 bytes with a 16-bit argument and 2,663
bytes with a 32-bit argument. All four still reserve 0x11C. The existing
2,655-byte source retains all 212 target stack operands, and both normal
links pass the 1,312-case retail input comparison. See
`.analysis/controller-get-input/key-byte-owner/`.

Five pinned probes vary the qualifiers on live GetInput storage.
Qualifying the key bytes, button accumulator, API result, or current
history bits reproduces the 2,655-byte baseline and all 22 relocations.
Qualifying the slot pointer itself grows the body to 2,680 bytes and
reserves 0x128. VC7.1 rejects the pointer's `__restrict` spelling with
C4235. The closest form still reserves 0x11C. See
`.analysis/controller-get-input/qualifier-probes/`.

Seven force-inlined helpers move the full history update, the repeat
calculation, or the pressed and released stores into their own scopes.
The pointer and reference forms, including variants that declare the
repeat locals inside the helper, all reproduce the 2,655-byte baseline,
the 0x11C frame, and all 22 relocations. Moving the history update into
an inline scope leaves the retail stack gap and keyboard register
schedule unexplained. See
`.analysis/controller-get-input/history-frontends/`.

Eight probes change how GetInput tests the controller assignments.
Switching on the two fixed slots emits 2,677 bytes and reserves the
target's 0x124 frame. All seven input-index references stay at
EBP-0x11C, while the two new slots each receive one write and two
comparisons. Retail has no references to those slots. Switching only the
indexed assignment emits 2,658 bytes and a 0x120 frame. The three inlined
predicates grow the frame to 0x12C or 0x130. See
`.analysis/controller-get-input/assignment-dispatch/`.

The matching TH09 input reader snapshots each slot assignment into a byte
before testing and passing it to the controller reader. Applying byte
snapshots to the two fixed TH095 slots, or to all three reads, emits
2,682 bytes and 583 instructions with a 0x120-byte frame. Binding all
three assignments as const references emits 2,697 bytes and 590
instructions with a 0x128-byte frame. The TH095 target reads the
assignment again at dispatch. Keep the repeated reads. The published
body remains 2,655 bytes and agrees with retail on all 1,312 cases in
both normal link layouts. The pinned probes are under
`.analysis/controller-get-input/cached-slot-assignments/`.

The backend-buffer probes use real storage for both keyboard APIs. A union
with one array per backend emits the same 2,655 bytes and 22 relocations as
the shared array. Declaring an array inside each branch produces a 0x21C
frame with different stack operands. Binding one reference per backend
produces the target's 0x124 frame and starts the Win32 mask in EDX. That
variant moves all seven input-index accesses to EBP-0x124 and adds 54
instructions for the two references. Retail keeps the index at EBP-0x11C.
The pinned probes are in
`.analysis/controller-get-input/backend-snapshots/`.

Five acquisition-sequence variants leave the frame at 0x11C. Sequencing
the Win32 call with the first key-mask update emits the same 2,655 bytes
and 22 relocations. Assigning the first mask, putting the call in the key
test, or grouping the first two masks emits 2,649–2,654 bytes with two
fewer instructions. Testing the DirectInput call's status inside the
condition moves the existing button clear before the call. The new
variants are under `.analysis/controller-get-input/key-acquisition-sequence/`.
The current linked layouts pass all 1,312 retail input cases.

Five accumulator-control variants try guarding the OR directly or
assigning a conditional result. Guarding every key emits 2,463 bytes.
Guarding the first Win32 key or the first key in each backend emits
2,651 or 2,647 bytes. All three reserve the current 0x11C frame.

A conditional assignment for the first key in each backend puts
two live temporaries below `inputIndex`. This reproduces the 0x124
frame and keeps all seven input-index operands at EBP-0x11C, but
emits 2,712 bytes and 585 instructions. The compiler writes each
temporary in both arms and then reads it. Retail leaves both slots
unused and emits 2,662 bytes and 579 instructions. The single Win32
conditional assignment emits 2,687 bytes with a 0x120 frame.
See `.analysis/controller-get-input/key-accumulator-branches/`.
The current links pass all 1,312 input behavior cases.

Six keyboard high-bit and value spellings leave the frame at 0x11C.
Testing for a clear bit and reversing the ternary arms emits the same
2,655 bytes and 22 relocations. Typing both L masks as `TouhouButton`
does the same. A comparison against the set bit, a `bool` cast, and a
complemented test increase the instruction count. Extracting the mask
with a signed shift emits 2,325 bytes in 479 instructions.

The paired key loads differ in register choice for all 25 Win32 keys
and the first 15 DirectInput keys. DirectInput resumes the baseline
register sequence at `DIK_LCONTROL @ 0x0041A163`, through the last ten
keys. See `.analysis/controller-get-input/key-normalization/`.

Splitting the two DirectInput key groups at that boundary into explicit
scopes or inlined reference helpers preserves the baseline bytes and all
22 relocations. Passing the mask by value and returning it emits 2,686
bytes in 583 instructions for either key group. In both cases the frame
grows to 0x120 and all seven input-index accesses move to its lowest slot.
See `.analysis/controller-get-input/key-groups/`.

### GetInput: observe the VC7.1 backend directly

TH09 uses the same `c2.dll` as TH095 (SHA-256 `bcd28f39b1798b07989c30a1df471cf87fc20e3802d130901a08f83800e6b81e`). Its [scratch-register trace](../../../th09-reconstruction/th09/docs/KNOWLEDGE_BASE.md#2026-11-21-player-movement-direction-join-and-scratch-allocation) identifies the local request at `0x10775ACC`, cursor update at `0x10776893`, and emission at `0x107B1490`. Trace an isolated `GetInput` with the canonical `/Od /Ob1` profile; its body and 22 COFF relocations are identical to the full Controller object. The rolling cursor requests EAX for the slot-index load, ECX for the keyboard-availability load, and EDX for the keyboard-buffer LEA. The call itself does not advance the cursor. The first Win32 key load is the next request, so it gets EAX; retail keeps the same LEA and call but loads the first key in EDX. All 172 baseline requests can be associated with emitted nodes. Reproducing the initial register difference requires changing allocation before or at that first load, not just renaming the later locals.

The frame and register cursors are separate. At `0x10775120`, C2 records the
frame size by rounding the stack cursor at `0x108A9218`. Both builds reach
`-0x11C` while allocating the named locals and the argument home through the
caller at `0x1076EE19`. Only the conditional-accumulator control then calls
through `0x10702F58` twice, to put backend temporaries `tv78` and `tv325`
below `inputIndex`. Both temporaries are written and read, and the first
Win32 key still gets EAX. The prologue constructor at `0x1077AFD7` consumes
the already computed `0x11C` or `0x124`; it does not add the eight bytes.
A write watch on `0x108A9218` shows the same path in the complete Controller
TU: after the function reset, every depth change comes from the generic
allocator, including the two extra requests in the private exact control.
The unoptimized watermark commit sees `-0x124` already allocated (its saved
watermark is `-0x11C`). `/RTC1` reaches `0x124` through a separate guard-slot
path and emits check code; `/O2` uses a different allocation path. See
`c2-temps/stack-cursor-writers.py` and `c2-trace/{frame-writes,cursor-watermark}.py`.
See also `.analysis/controller-get-input/c2-trace/*-stack-cursor.log` and the
assembly listings under `build/controller-get-input/c2-trace/`.

The four-byte gap in `GameWindow::Present @ 0x00420920` has a natural
precedent in both VC7 releases. TH07's `Present` keeps `0x10C` with or without
`/GL`; removing `AnmManager::ReleaseSurfaces` or disabling inline attempts
with `/Ob0` or `inline_depth(0)` removes the extra dword, while removing any
other individual reset-arm action leaves it. The call to `ReleaseSurfaces`
remains out of line throughout. Under TH095's pinned 3077 profile, making the
real `ReleaseSurfaces` definition inline also lets a private `Present` build
omit `presentScratch` and still match all 231 bytes and 19 relocations. The
production `Present` source was not changed in this Controller investigation.

This mechanism does not directly solve `GetInput`: marking its real
`GetControllerInput` callee inline leaves the three calls out of line but
imports 348 bytes of locals per attempt. The frame becomes `0x530`; the
formal moves with it because these slots are allocated before `inputIndex`,
not in the target's post-parameter class. The keyboard register schedule is
unchanged. See `c2-temps/{th07-present,present-control,abandoned-inline}.py`
and `c2-trace/mark-real-callee-inline-full-stack-cursor.log`.
Moving the inline definition after `GetInput` does not limit the aborted
attempt to the forward declaration. The complete COFF body and relocation
records agree with the earlier-definition probe; C2 still allocates three
344-byte records and their four-byte companions before `inputIndex`.
Suppressing the inline attempt leaves the phase-only `0x11C` frame,
not a partial reservation (`c2-temps/late-inline-callee.py`).

Discarded ternaries, identical arms, inline aggregate/reference arguments,
and a helper-local `optimize("g", on)` did not leave unused frame space in
the GetInput probes. The pragma on the caller changes its real local
allocation instead.

TH09 does provide a positive control with natural source: pinned `/O2`
rebuilds of `DrawInner` and `DrawInnerFlippedX` match all 1,067 bytes and
91 relocation destinations each. The listings name two `tv` values sharing
`EBP-0x0C` even though neither value has a final operand there. In a traced
isolated `DrawInner` build, C2 first allocates through `-0x20`, resets the
cursor, then rebuilds the frame through the optimized allocator returning at
`0x10790F2A`. The exact three slots end at `-0x0C`; only `-0x04/-0x08` are
used. Cutting the viewport test removes this second allocation entirely.
TH09's `CalcItemBoxCollision` reaches the same allocator in its exact
121-byte `/O2` build, but for two 12-byte position vectors. The planar
check leaves a `z` member untouched at the bottom of the frame; changing
to two XY-only vectors reduces the reservation from `0x18` to `0x10`.
An authored-ledger scan of TH09 and TH10 found no other eight-byte tail
in a complete decode with this EBP prologue. See
`c2-temps/{th09-collision-frame,adjacent-frames}.py`.
This is a different allocator from GetInput's `/Od` selector controls.
Removing color mixing does not remove the residue. Reducing the bounds to a
standalone probe, or compiling those comparisons under `/Od`, also fails to
retain it.
In TH095, turning off global optimization inside the `/O2` GetInput gives
exactly the `/Od` body and all 22 relocations, including the shallow frame.
Size tuning keeps that shallow frame while changing instructions. See the
adjacent listings under `build/controller-get-input/adjacent/` and the
profile controls in `.analysis/controller-get-input/c2-temps/`.

TH09's exact long OR expression compiles to 2,011 bytes here and removes the
target's repeated accumulator stores. Keeping those stores in a comma
expression produces the original 2,655 bytes. TH10's exact poller packs keys
with shifts and uses VC7.1 build 6030 with `/GL`. A pinned-linker control
identifies Rich products `0x0063/0x0064` as LTCG C/C++, versus native
`0x005F/0x0060`. TH10 records `0x0064` at 6030; neither retail TH095 nor TH09
records either LTCG product. The mixed Rich records are not per-function
attributions: for example, the pinned SDK's `User32.lib` and `WinMM.lib`
already supply `0x005D` objects at builds 2067 and 2179 respectively. Adding
`/GL` to TH095's 3077 Controller-only compile and linking with the unchanged
normal object set leaves the entire 2,655-byte nonrelocation shape, `0x11C` frame and first-key EAX unchanged.
See `c2-temps/rich-codegen-classes.py`. Further typed mask/return and buffer conversion
probes do not reproduce the target register phase and frame either. Passing
`inputIndex` through an inline poller by value, pointer or reference, and
extracting the shared history update into an inline helper, preserve the
baseline code and all relocations. So do a reference-returning snapshot
reader and mutating key-merge templates returning the accumulated mask.
No source or exact ledger changed; all seven existing Controller units
replayed with no relocation retags.

A fresh phase-only control narrows the register problem. The three discarded
short-circuit expressions before `VK_UP`, `DIK_UP` and `DIK_LCONTROL` each
consume two local register requests. GDB sees the byte and word requests
advance the cursor at `0x10776893`, but the six nodes never reach the emitter.
The 2,662-byte object resolves all 22 relocation fields and matches
2,573/2,574 comparable bytes: only the immediate byte at `+0x5` (`0x11C`
versus `0x124`) differs. The isolated and full-TU controls agree. These
expressions are diagnostics, not input logic. Casting the discarded logical
result to `bool` instead materializes a temporary below the parameter and
adds instructions; two boolean values in the same expression can fill the
whole `0x124` frame, but their stores remain. Status-returning inline helpers
with real checks likewise retain the temporary accesses or emit the baseline.
A switch storing its selector keeps the store even when every label leads to
the same body. See `phase-cursor/` and `c2-trace/logical-all-three.trace` under
`.analysis/controller-get-input/`.

A hardware watchpoint shows that the first discarded load is unlinked by
`0x10796C9F`, on the `0x10793AE6` path. The frame decision at `0x10775120`
precedes this cleanup. The discarded-`bool` control reserves one byte at
`EBP-0x11D` and rounds the frame to `0x120`; a discarded wide operand reserves
eight bytes after `inputIndex` and reaches `0x124`. The wide shift retains a
helper call, but pure wide addition also retains both stores after the
comparisons disappear. Deep integer expressions that force scratch spills
retain their stack stores too. The cleanup can leave an already allocated
frame and delete pure register work, but these probes do not show it deleting
the temporary's defining stores. See `c2-trace/*-discard-order.log` and the
`phase-cursor/` lowering controls.

Whole-block elimination can leave both target-shaped slots behind under
`/Od`. A diagnostic `goto` bypasses two switches: C2 allocates their selectors
at `EBP-0x120/-0x124` through `0x10702F58`, but emits neither store nor any
of their dispatch instructions. All seven `inputIndex` operands stay at
`EBP-0x11C`. The object differs from the baseline only at the frame immediate;
the same selectors on a reachable path emit both stores. Constant `if` guards
are not equivalent to the bypass in this compiler: the tested forms still
emit the guarded switches. The selector stores and uses of both controls
are still on the active IR chain when C2 records the frame. Before instruction
selection, `0x107B0B1F` walks the statements after the bypass and relinks the
chain at `0x10741F7A` and `0x107742A9`. The cursor remains `-0x124`. The
reachable control retains both stores and uses through selection. This is
whole-statement pruning, not a dead-store optimization of the selector's
definition. Zero-retry `for`/`while` forms and a repeated validation of
`S_OK` inside the success arm do not create such a bypass under `/Od`: the
tested forms still lower the status-body operations. An exhaustive `bool`
selector also retains its store even with an unreachable default. See
`c2-trace/temp-flow-flags.py`, `temp-flow-watch.py`, and
`c2-temps/{retry-loop-residue,validated-path-residue,switch-closed-domain}.py`.

Combining the bypass with the three phase controls reproduces all 2,662 bytes
in both the isolated and full Controller objects: 2,574 comparable bytes and
22 fields resolved against the global ledger, the matched controller callee,
and the retail Win32 IAT. The diagnostic establishes that the stack and
register effects can coexist in stock build 3077. Its bypassed switches and
discarded predicates are not source candidates. Look for a real input
control-flow shape that loses an entire compiler-generated path after
allocation, rather than a dead-value pass that drops individual stack stores.
See `c2-temps/reachability.py`, `c2-temps/combined-private-compare.json`, and
`c2-trace/combined-private-control-stack-cursor.log` under
`.analysis/controller-get-input/`.

An unreachable-edge guard gives a second way to reproduce the register
schedule. At each of the three key boundaries, two narrow checks branching
only to `__assume(0)` disappear but advance the scratch cursor. All 22
relocation records agree with the full diagnostic, and the only remaining
byte difference is again the frame at `+0x5`. A wide guard reaches `0x124`
only with target-absent stores; short-circuiting its wide operand removes both
the stores and the reservation. This distinguishes pruning a reachable test
from pruning a whole block that already owns temporaries. A separate
full-TU diagnostic puts `__assume(0)` at the start of an arm containing two
switches. Both selector stores and uses survive frame sizing and C2
preparation, then vanish before lowering, leaving the `0x124` frame. Moving
the assumption after the switches preserves both stores and uses. With three
narrow tests on the eliminated edge, the first variant also matches all
2,662 bytes and 22 anchored relocations. Unlike this intrinsic, literal
constant and type-range guards leave the switch bodies in the output. See
`c2-temps/folded-dispatch-edges.py` and the paired `temp-flow-flags` traces
for `assert-guarded-handler-same-load-count` and `assert-after-handler`.

An early exit from an inlined `do` loop can leave the same tail without
an explicit `goto` or `__assume`. In the probe, the two merge temporaries
belong to the loop condition itself; when all body paths return or break,
C2 drops their stores and uses before lowering and matches 2,662 bytes and
22 relocations. Replacing `break` with `continue` reaches the condition and
retains both homes. A skipped `for` increment behaves like the skipped
`do` condition. The tested condition is diagnostic; a maintained version
would need a real continuation path. The two TH095 keyboard mapping rows do
not provide one: the target copies them between the configuration and slot
arrays, but `GetInput` uses fixed key codes and `GetControllerInput` reads
only the joystick row.

The bypass, assumption and early return all reach
`0x107B0B1F` from `0x107B3233` with an already-terminating IR node;
the live `continue` control never unlinks the selector expressions there.
An actually reachable scan stays in the output even when the caller ignores
its result. A direct slot-range assumption leaves the shallow frame;
giving the same check a switch or a wide comparison keeps the resulting
stack stores. Passing two conditional diagnostic values to a `noreturn`
inline rejection function also keeps both stores: they precede the
assumption, even though the call itself disappears. See
`c2-trace/selector-delete-parent.py` and `c2-temps/{implicit-transfer,
slot-binding-xrefs,live-scan-loop,precondition-flow,invalid-slot-call-edges}.py`.

TH09's exact `SampleNetworkInput` has a full/left/right layout switch for
each keyboard backend. Recompiling it with `/Od` keeps `side` at
`EBP-0x12C` and places the live selectors at `-0x130/-0x134`. Forcing full
layout with `true` or an inline constant return still emits both selectors;
using `/O2` removes them along with the tail. A private unconditional
transfer around both real switches keeps the untouched eight-byte tail and
changes register phase: C2 makes 76 scratch requests per bypassed switch
before discarding the corresponding nodes. Jumping into the full-layout
case moves those phase changes to either side of the case as its position
changes. The TH095 cross-probe puts the Win32 full case first and the
DirectInput full case in the middle. Equivalent key-mask expressions in the
skipped cases can reproduce the entire retail schedule: the traced runs of
2, 45, 23, and 26 discarded scratch requests rotate the three-register
cursor by 2, 0, 2, and 2. Two such probes match all 2,662 bytes and 22
anchored relocations without separate phase wrappers, preserve the seven
neighboring Controller bodies, and agree with the isolated compile. This
shows how the same two switches can account for both the frame and phase.
The slot constructors at TH095 `0x0041BC00` and TH09 `0x0042B010`
initialize identical nine-word keyboard rows at `+0x6A` and `+0x7C`, though
their joystick rows differ. A third private exact probe uses these real
TH095 rows in the bypassed cases instead of TH09's hard-coded left/right
maps. It reproduces the same body and relocations in the complete and
isolated objects. Its four pruned groups make 2, 72, 38 and 30 requests,
but the last group advances the cursor 38 steps: eight requests skip one
register. Request count alone does not give the phase. The two different
bypassed maps yielding the same body also mean the byte comparison cannot
identify which map, if either, was in the source.

See `key-row-lineage.py`, `c2-temps/{th09-network-layout-selector,layout-label-phases,slot-key-map-frontier}.py`,
`c2-temps/mapped-right-command-and-axis-slot-key-map-frontier-compare.json`,
and `c2-trace/mapped-right-command-and-axis.trace`.

In the same profile, constant backend template arguments do not make
`switch` remove either key map. Logical dispatch removes the unselected map
but leaves literal tests. The target's two joystick setters each have two
conditional dwords below their register-argument homes, and both are read.
Specializing the byte-state setter on fixed key and mask without its runtime
binding guard makes its ignored native return disappear without changing the
GetInput frame. A logical return at the same sites reaches `0x124`, but still
emits both merge stores on all tested CPU tuning settings. See
`c2-temps/{eliminated-guards,specialized-keymaps,reused-digital-binding}.py`.

Imperative conditional returns can reproduce the phase without `__assume`
or bare discarded expressions. In the three-wrapper control, capture reports
whether either Up binding is active, reacquisition reports readiness before
window close, and the last gameplay-key update reports gameplay activity.
The caller ignores these return values. The helper side effects remain, the
return branches disappear, and all 22 fields and 2,573/2,574 comparable
bytes agree. Only `+0x5` still differs. Replacing each diagnostic return
with ordinary live key-mask expressions did not preserve this schedule:
operand order and threshold tests change registers, but not to retail's
sequence. See `c2-temps/ordinary-mask-boundaries.py`.

Widening the capture return alone leaves the frame unchanged. Routing it
through `switch` retains a selector store and changes the body. See
`c2-temps/conditional-return-paths.py` and `branch-status-live-conditions-compare.json`.

The remaining gap is not a return-width or cross-TU inlining choice. Chained
reference and pointer returns from the capture helper preserve the one-byte
residual. A conditional reference instead leaves one frontend result home and
one backend merge slot; it moves `inputIndex` to `-0x120` and accesses both
extra homes. A real `GetDeviceState` status owner written in place also keeps
the one-byte residual, whereas returning that owner by value moves
`inputIndex` to `-0x124` and emits the copies. Returning a Win32 buffer view
with a `BOOL` status is the same allocation class: the trace places the
view and its C++ temporaries before `inputIndex`, whether the caller reads
through the view or discards it. See `c2-temps/capture-view-result.py`.

Native inlining inherits the caller's optimization settings in these
probes. With `/O2` and `#pragma optimize("g", off)` on `GetInput`, enabling
`g` on a capture helper shrinks the separately emitted switch reader from
154 to 73 bytes. The complete inlined `GetInput` bytes and relocations do
not change; both selector stores remain (`c2-temps/native-helper-opts.py`).
Likewise, `/O2 /GL` status helpers inline into an `/Od /GL` caller but keep
the caller's allocation behavior: branch returns leave no extra frame, and
`switch` returns keep their selector store. A catch around the capture wrapper is
rejected for inlining: even with a late definition of the nonthrowing reader,
GetInput's Win32 IAT relocation becomes a direct call to the wrapper. A
linked `/GL /LTCG` micro-probe keeps that call out of line as well, including
when the helper is built with `/O2`. Moving the catch into `GetInput` does
not help: even a try body containing only a key load and mask merge retains
the EH registration and handler relocations (`pure-key-exception-edges.py`). See `c2-temps/{status-carriers,
live-dinput-status,ltcg-status-carriers,late-exception-edges,ltcg-exception-edges}.py`.

Factoring the two real keyboard paths into inline helpers still reproduces
that one-byte residual with imperative dispatch. A conditional call to two
`void` helpers reserves a dword *after* `inputIndex`, but emits two zero
stores to it. Using the conditional capture result to select the activity
report reserves the full `0x124` frame while preserving `inputIndex`;
both compiler-generated merge homes are accessed. Casting both arms of a
mask-returning conditional to `void` removes the stores and the reservation
together. Likewise, inline pad dispatch returning the merged mask still leaves `0x11C`.
Reporting which directions changed caches a live before-mask and moves the
formal instead. A stateless reader policy leaves an unused named home and
moves `inputIndex` to `-0x120`, even if the surrounding poller's index is
passed by reference. The tested C2 compatibility flags, traced through
`_InvokeCompilerPass`, do not change either allocation behavior. Starting
with `/O2` and disabling global optimization per function also preserves
the live merge and conversion homes. See `c2-temps/{backend-join-results,
pad-commit-status,input-policies,backend-option-guards,selective-profiles}.py`.

Returning the Up mask from an inline constant getter delays folding enough
for two real selector homes after `inputIndex`. Unlike the literal mask,
these two assignments still branch, store the chosen values, and read them
back. An inline constant retry policy and a dense constant status switch
likewise retain their handler bodies. In a smaller fastcall probe, the
bypassed-switch control leaves the expected eight-byte gap, but none of the
109 live status-return forms does. See `c2-temps/{late-constant-mask,
retry-loop-residue,static-dispatch-residue,micro-return-spills}.py`.
Discarded inline call arguments either vanish before stack allocation or
retain their merge stores. Equal literal key-code arms fold before either
selector is allocated. The same constants returned by inline getters leave
both merge homes live, even when both arms call the same getter. Moving the
capture into a comma expression does not change that allocation. A micro
probe of conditional aliases and lvalues likewise retains the writes to
its merge homes. The only small gap in those live variants is two bytes of
alignment after two byte-sized homes; the bypassed control still leaves
an untouched eight bytes. See `c2-temps/{equal-status-joins,capture-use-edge,
micro-alias-lowering}.py`.

An ignored intrinsic `memcmp` also vanishes without a frame change.
Using `__noop` for conditional diagnostic arguments leaves the function
bytes and relocations unchanged; passing the same arguments to an empty
inline function still emits their two merge stores. See
`c2-temps/intrinsic-diagnostic-erasure.py`.

Explicit `__fastcall` on the seven Controller APIs
leaves their bytes and relocations unchanged when the TU defaults to `/Gd`
or `/Gz` instead of `/Gr`; changing the inline helpers' conventions does not
change the result. Changing the slot parameter to another 32-bit scalar
or an enum preserves the same `0x11C` frame and bytes with signed dispatch
retained; a 16-bit parameter stores CX instead of ECX. Aligning the formal
or its typedef to four bytes changes nothing. Build 3077 rejects eight
or sixteen on a by-value formal (`C2719`). See `c2-temps/{discarded-report-arguments,
intrinsic-buffer-residue,controller-explicit-abi,slot-abi-representations,
slot-home-alignment}.py`.

SDK C-interface controls compiled through both `/TC` and `/TP` have identical
bodies and relocation records in their diagnostic carrier. They both retain
the baseline `0x11C` frame and Win32 EAX start, so changing the frontend dialect
alone is not a route to the missing phase or frame. Passing the DirectInput
method by member-pointer reference reaches `0x124` only by materializing the
receiver and virtual thunk; it moves the argument home to `-0x124` and changes
the call destination. `/GS` puts its cookie before the keyboard buffer via
ordinary local allocation; `/RTCs` rebuilds the frame after the ordinary
pass and guards the buffer through `0x10804482`. Both reach `0x124`, but
change local homes and emit extra code. Disabling stack checks at the
function restores its baseline frame. Aligning the keyboard buffer beyond
four bytes emits a realigning prologue absent in retail. `/ZI` reserves
an untouched tail by a separate route: `0x108162CF` adds `0x40` before frame
sizing, yielding `0x15C`. It requires disabling `/Ob1` and moves the actual
`inputIndex` home to `-0x04` in the maintained source. `/Gm` and `/Z7` leave
ordinary code unchanged. See `c2-trace/{allocation-sites,debug-frame-reserve}.py`
and `c2-temps/{frame-profile,member-pointers,backend-option-guards}.py`.

A floating comparison of two key samples allocates two backend dwords below
`inputIndex` through `0x10702F58`, but emits their stores and x87 loads.
Returning the arithmetic value without comparing it removes both the stores
and the reservation when the caller ignores the result. An unsigned Win32
status-to-float comparison instead allocates one eight-byte home via the
same allocator. Its `fild` still reads that home, like the exact
`Rng::GetRandomF32`. Branching solely to `__assume(0)` on an unsigned-to-float
range check still emits both stores, `fild`, and `fcomp`; it does not behave
like the narrow integer assumption. Moving the slot tests into the
argument of `__assume` instead preserves the one-byte-off control exactly,
even with conditional capacities or an inline switch. An optional action
report returning a ternary reserves two dwords but writes both. Passing a
null sink likewise leaves its guard and stores. A compile-time report
policy with an entry `__assume(Report)` gives a different result: two
switch reports before the first key merge of each backend and an ordinary
conditional report before Skip reproduce all 2,662 bytes and 22 anchored
relocations without split layouts or API-status phase wrappers.

The actual joystick setter independently matches with its decoding factored
into `KeyAction`. Two newer private probes call that same decoder inside
ordinary conditional reports in the poller instead of using switches. Both
match `GetInput` and leave all seven neighboring bodies unchanged.
`GetControllerInput` stores the Shoot setter's returned mask at `0x00419752`
but never reads that home. The return computation is target-observed even
though the caller does not use the value.

A fixed-versus-configured binding probe shares the entire bound-key merge,
not just the decoder, with the exact joystick setter. The poller and all
seven neighboring functions match when the setter calls the bound operation
directly and the poller selects the fixed arm. Choosing the bound arm through
the same dispatcher shifts the setter's first merge by one register request.
The fixed-only control reproduces the earlier `0x11C` body: the dispatcher
accounts for the otherwise untouched tail and the phase shifts. This is still
a private diagnostic; no retail keyboard caller selects its configurable arm.
See `c2-temps/fixed-and-bound-key-merge.py` (`command` mode) and
`c2-temps/fixed-and-bound-layered-required-caller-compare.json`.

Using the optional wrapper itself in the real setter still changes code:
the returned-value form adds a join and grows the body from 118 to 124
bytes. The void-accumulator form can keep all stack homes and the
poller's `0x124` frame, but one discarded request rotates the setter's
registers. Putting pointer constraints inside the shared helper can fix
the active setter while making the disabled caller store a null pointer
in its frame. See `shared-key-result.py` (`report-store`, `void-merge`) and
`shared-key-result-up-bool-if-compare.json` under `c2-temps/`.
A single ternary return with assumptions in its arms still leaves result
stores in the true specialization (130 bytes or more). Imperative returns
can restore the setter's 118-byte length, but the allocation trace shows
why they do not match: the inline result replaces the second backend
conditional slot with a named home *before* both register formals. The
poller also loses the tail on this path (`shared-key-result.py return-shape`). A deferred void
receiver preserves the real 118-byte setter, but it does not supply the
retail frame: binding literal masks by reference reaches `0x124` with
three live word stores and a moved `inputIndex`. Passing masks by value
or referencing static constants removes those stores and the reservation
together. Eager receivers instead keep the mask computation in the poller. Gating
only the pressed-bit mask preserves the real setter too, but the disabled
poller still emits the conditional-result stores even with a zero pressed
bit. A compiler-constant no-report policy must suppress those stores
without suppressing their allocation.
See `c2-temps/{optional-key-receiver,shared-key-result,key-report-receiver-types}.py`
and `c2-temps/mixed-conditional-optional-key-receiver-compare.json`.
MMX capture-report probes realign the
frame and retain MMX instructions even when the report's result is ignored
(`c2-temps/mmx-capture-reports.py`). In a scan of target bodies with an
immediate register-argument home, GetInput was the only one with a wholly
untouched dword below that home. See `c2-temps/{axis-projection,
unsigned-conversion,conversion-assume-edge,postparameter-holes}.py` and
`c2-trace/backend-temp-origin.py`.

An inline history increment returning `inputBitIndex++` keeps the old-index
store even when the caller discards the result. Unlike the live postfix
address argument in `PhotoStageSlot::Build`, returning an unused
`&heldFrames[index++]` drops the pointer computation but retains the
postfix spill. Advancing first and returning the previous element's
address leaves `0x11C` again. See `c2-temps/{postfix-history,postfix-address-cursor}.py`.

Extracting the DirectInput path and returning its existing `HRESULT` keeps
the one-byte residual. Returning early from the two real reacquisition
paths also keeps `0x11C`, but changes the register schedule. A `switch` on
the same `HRESULT` retains a selector store in `0x120`, even if it still
uses two distinct reacquisition calls. The joystick retry loops in the
same TU accept an ordinary `for` or a direct status identity, but moving
those live checks to guarded `do` loops changes the emitted branches.
See `c2-temps/{dinput-return-frontier,joystick-loop-frontier}.py`.

### GetInput canonical exact closure

The maintained `Controller.cpp` uses one inline digital-input merge for the
Win32 and DirectInput keyboard layouts and the configured DirectInput pad
binding. Both keyboard layouts use the retail fixed keys; only the pad caller
supplies a configured button. `__if_exists(Layout::Apply)` selects the fixed
layout, which returns after applying the snapshot. The other instantiation
merges a single button with the same decoder used by the setter's return value.

With VC7.1 build 3077, C2 allocates two four-byte temporaries through
`0x10702F58` after the `inputIndex` home at `EBP-0x11C`. Neither slot is
referenced by the final body. Moving the bound arm behind `__if_not_exists`
removes it before inlining, shrinks the frame from `0x124` to `0x11C`, and
leaves the 50 key-load registers unchanged. The assertions supply a separate
register-allocation effect: removing the non-null contract changes all 50
key-load registers; removing the gameplay-only mask assertion changes only
the last ten, starting at `DIK_LCONTROL`. The first contract follows from the
addresses of `GetInput`'s two locals. The second follows from the zeroed
accumulator and the first 15 DirectInput key merges; the retail boundary check
observed all gameplay bits and no command bits in 560 reaches. Assertion-enabled
builds diagnose a violated contract; neither check emits instructions in the
compared build. This reproduces retail emission
without establishing the spelling of the original retail source.

`python3 scripts/replay-exact-units.py --source src/Controller.cpp` passes all
eight units, including `controller-get-input` at `0x00419AE0`–`0x0041A545`:
2,662 bytes and 22 relocations anchored to the verified globals, IAT and
`GetControllerInput` entry. The next ten bytes are alignment padding. Both
normal link orders resolve all 22 operands to their new destinations and
match retail in the 1,312-case input fixture and the two-device pad checks.
Local evidence is under `.analysis/controller-get-input/`: `production-codegen.log`,
`controller-layout-canonical-get-input.json`, `production-artifact-audit.log`, and
`controller-layout-production-normal.log`.

Clang 18 targeting Windows i686 GNU emits the maintained Controller object
with `-fms-extensions`; MinGW GCC rejects `__if_exists` and `__assume`.
Two standard-template controls kept the original assumptions but replaced the
layout test: an explicit specialization kept the 2,662-byte extent and all
22 relocations but shrank the frame to `0x11C`, while an inlined `TryMerge`
result grew the body to 2,812 bytes. Neither is an exact replacement. See
`.analysis/controller-portable-merge/` for the compiler outputs.

### ANM x87 frontend exhaustion and exact closure (2026-09-08)

The three former ANM residuals are independently target-attested and now
canonical exact under a deliberately narrow, user-authorized inline-x87
exception. Ghidra shows direct `FRNDINT` instructions in `DrawInner` at
`0x0043ED77`, `0x0043ED85`, `0x0043ED93`, and `0x0043EDA1`; `Draw2D` has
`FSINCOS` at `0x0043FA7B`; and `ProjectCameraFacingQuad` has `FSINCOS` at
`0x0043FC7B` and `0x0043FEB3`.

A fresh stock build-3077 oracle compiled paired float/double `sin`/`cos`
expressions, both evaluation orders, structure-return variants, and the direct
rotation shape under `/O2 /Ob2 /GX- /GR- /Oi`.  Every accepted form emits
separate `FSIN` and `FCOS`, never `FSINCOS`.  Separate probes for `sincos`,
`fsincos`, `_sincos`, `rndint`, `frndint`, `_rndint`, `_frnd`, `_CIsin`, and
`_CIcos` are rejected as unavailable intrinsics (`C4163`).  The three probe
inputs are SHA-256
`c9d70a0786c21a26fbee6e7104e11af1f3459c92d7b6a4ada24b1a715712c325`,
`f350cf1d880750c88f320aa3956e0687f1d998ccb78e2798aa723186597201fa`, and
`159fdb2480a1a07d8f2960bb82334ae6faf47f1c5591dff70315cdc02ecef892`.

The stock build-3077 frontend binary independently places `sincos`/`rndint` in
its contiguous inline-assembler mnemonic table, while the bundled CRT and
Platform SDK headers expose no `sincos`, `fsincos`, or `frndint` declaration.
`D3DXMatrixRotationZ` is external rather than header-inline. This exhausts the
available clean-frontend surface and explains why the exact source requires
the compiler's inline assembler for these opcodes.

An expanded per-name `#pragma intrinsic` whitelist oracle tested 34 names. Only the
`sin`, `cos`, and `sqrt` positive controls are accepted. All 31 `sincos`/`fsincos` and
`frnd`/`rndint`/`rint`/`nearbyint`/`round` spellings, including one- and two-underscore
variants, receive C4163; no generated object contains `FSINCOS` or `FRNDINT`. The TH08
source family supplies the missing source provenance: its `DrawInner` spells the same
four-value `FRNDINT` stack sequence in `__asm`, and its `sincos` macro expands to `FLD`,
`FSINCOS`, and two `FSTP` instructions.

The reconstruction therefore uses assembly only at those four source sites:
one four-value `FRNDINT` block in `DrawInner`, one `FSINCOS` block in `Draw2D`,
and two intentionally repeated `FSINCOS` blocks in
`ProjectCameraFacingQuad`. Each site has a detailed inline decision comment
covering target addresses, failed clean-front-end alternatives, TH08
provenance, portable fallback, and exception scope. Fully live aggregates close
the projection core's local allocation without dead storage or padding.

Canonical relocation-aware replay is exact for `anm-draw-inner` (1,497 bytes,
93 relocations), `anm-draw-2d` (542 bytes, 16 relocations), and
`anm-project-camera-facing-quad` (1,163 bytes, 26 relocations). All 18 accepted
units sharing `AnmDrawCore.cpp` also cold-replay exact. This exception is not a
general assembly policy: copied target bytes, inert compiler-shaping artifacts,
and assembly in any other function remain prohibited absent explicit user
authorization and independent target/source-family evidence.

## Scene queue words and inline argument homes (SEM-338)

A compiler fence placed before a count load inside a force-inline Size helper
can require preserving the already-evaluated queue-pointer argument. In the
complete asset worker this changed the frame from 0x2B4 to 0x2D4 and the body
from 3,070 to 3,181 bytes. The final semantic contract uses an atomic status
snapshot and a separate acquire after the positive count test, before payload
access. That removes the unnecessary pre-load fence and preserves the complete
worker; it is not permission to omit acquisition from actual payload readers.

Pop's real word-object assignment also matters: explicit scalar-field copies
emit 93 bytes rather than target 91 under pinned VC7.1 3077. The platform word
backend keeps each four-byte object copy between compiler barriers for that
compiler and uses scalar atomic copies on modern backends. Exact and normal
VC7.1 use the same binding and one owner layout. The source must still account
for the count word copied into slot 15, with no pointer-array overrun or selected
type. Minimal/full target, independent normal and native publication receipts
are recorded in SEM-338.

## ANM quad scalar-copy and construction oracle (SEM-352)

SetupVertexBuffer's canonical Float3/Float2 owners and eight scalar UV copies
preserve the full 682-byte target body. Replacing the UV scalars with four
Float2 aggregate assignments emits 671 bytes. This is an ordinary source-shape
distinction; no integer/float alias, selector, padding or adapter is required.
Twenty copy-global identities change type while all raw function bytes,
relocation positions/kinds/addends and physical targets stay fixed.

A Float3 member also naturally emits the target's 53-byte, four-element,
24-byte-stride CRT construction walk at 0x00494150. Its generic 35-byte
construction helper is unchanged from the same baseline object. Neither
receives authored credit. Whole-normal preservation must account for the one
additional construction root rather than pretend every emitted root set is fixed.
The copy's +0x0C word and rendering role remain unknown. See
[the target and ownership contract](ANM_QUAD_VERTICES.md).

## Shared ANM 28-byte wire and flags oracle (SEM-353)

Both declaration-only and natural AnmVertex controls preserve the target.
The existing Float3/RHW/ZunColor/Float2 declaration can replace the three flat
copies and their scalar field paths without an emission adapter. Direct color
members remove nine reinterpret casts. The legacy ECL first-use site must
import the complete shared wire itself: merely adding it to Main leaves its
inline buffer/trail element incomplete. Explicit ::ZunColor preserves the
ancestral global-color ABI in that legacy parent.

The existing normal DrawInner flags enum also works in exact output, so its
profile selector and numeric alias layer are retired. Four existing x87
blocks retain their instruction sequences; only working-quad member paths
change where required. Complete bytes, addends and physical references stay
fixed in 81 focused methods across the geometry, manager, Main and ECL objects.
Two method decorations and the global quad decoration follow the canonical
vertex type. This is identity maintenance, not new authored credit. See
[the representation and boundary](ANM_VERTEX_BATCH.md).
