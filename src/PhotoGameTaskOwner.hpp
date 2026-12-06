#pragma once

namespace th095
{
struct PhotoGameTask;

// GameTaskInf publishes itself here before starting asynchronous load.
// Supervisor::photoGameTask is a separate scene-transition reference.
extern PhotoGameTask *g_ActivePhotoGameTask;
}
