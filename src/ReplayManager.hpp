#ifndef TH095_REPLAY_MANAGER_HPP
#define TH095_REPLAY_MANAGER_HPP

#include "Global.hpp"
#include "ReplayFileFormat.hpp"
#include "ReplayManagerMode.hpp"

namespace th095
{

enum
{
    REPLAY_RECORDING_INPUT_ALLOCATION_SIZE = 0x69780,
};

struct ReplayManager
{
    ReplayManagerMode mode;          // +0x000
    ReplayFileHeader *ownedFileHeader; // +0x004; owning allocation root
    ReplayInputData *ownedInputData; // +0x008; allocation root in every mode
    u8 *fpsStreamBase;               // +0x00c; record owner, playback/load interior view
    ReplayInputFrame *inputCursor;   // +0x010; borrows from ownedInputData
    u8 *fpsCursor;                   // +0x014
    u8 replayFps;                    // +0x018
    u8 unknown019[3];
    i32 frameCounter;                // +0x01c
    ReplayInputData *activeInputData; // +0x020
    char path[0x100];                // +0x024
    ChainElem *calcChain;            // +0x124
    ChainElem *drawChain;            // +0x128

    ReplayManager();
    ~ReplayManager();

    ZunResult Initialize(i32 mode, char *path);
    ZunResult WriteReplay(char *path, char *replayName);
    ZunResult LoadReplay(char *path);

    static ReplayManager *Create(i32 mode, char *path);
    static ReplayManager *Load(char *path);
    static void Destroy(ReplayManager *replayManager);
    ChainCallbackResult ProcessFrame();
    ChainCallbackResult DrawFps();
    static ChainCallbackResult __fastcall OnUpdate(ReplayManager *replayManager);
    static ChainCallbackResult __fastcall OnDraw(ReplayManager *replayManager);
};

typedef char ReplayManagerCalcChainAt124[
    (offsetof(ReplayManager, calcChain) == 0x124) ? 1 : -1];
typedef char ReplayManagerSizeIs12C[
    (sizeof(ReplayManager) == 0x12c) ? 1 : -1];

DIFFABLE_EXTERN(ReplayManager *, g_ReplayManager);

} // namespace th095

#endif
