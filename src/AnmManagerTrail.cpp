#include "AnmManager.hpp"

namespace th095
{

// Random motion of the pulsing fan, per frame.
#define RADIAL_TRAIL_UV_DRIFT (1.0f / 120.0f)
#define RADIAL_TRAIL_RADIUS 80.0f
#define RADIAL_TRAIL_RADIUS_SCATTER 8.0f
#define RADIAL_TRAIL_VELOCITY_STEP (1.0f / 30.0f)
#define RADIAL_TRAIL_VELOCITY_LIMIT (1.0f / 15.0f)

typedef char RadialTrailFanLayout[
    (offsetof(PulsingRadialTrailData, radii) == RADIAL_TRAIL_FAN_VERTEX_COUNT * sizeof(AnmVertex) &&
     offsetof(PulsingRadialTrailData, uvVelocity) == 0x4a4) ? 1 : -1];

// InitializePulsingRadialTrail materializes the allocation size at EBP-0x40
// and the old pointer at EBP-0x3C. Direct CRT calls lose those homes; plain
// named locals preserve the size but not the instruction sequence. Qualifying
// these by-value parameters preserves the original VC7.1 stores and reloads.
static inline void *AllocateTrailStorage(volatile size_t bytes)
{
    return malloc(bytes);
}

static inline void FreeTrailStorage(void *volatile buffer)
{
    free(buffer);
}

ZunResult AnmVm::InitializePulsingRadialTrail()
{
    PulsingRadialTrailData *ownedData;
    AnmVertex *currentVertex;
    f32 angle;
    f32 radialVelocity;
    i32 i;
    Float3 direction;

    if (this->ownedRenderData != NULL)
    {
        FreeTrailStorage(this->ownedRenderData);
    }

    this->ownedRenderData = AllocateTrailStorage(sizeof(PulsingRadialTrailData));
    this->positionCallback = UpdatePulsingRadialTrail;
    this->drawCallback = DrawPulsingRadialTrail;

    ownedData = static_cast<PulsingRadialTrailData *>(this->ownedRenderData);
    ownedData->uvVelocity.x = g_Rng.GetRandomF32Signed() * RADIAL_TRAIL_UV_DRIFT;
    ownedData->uvVelocity.y = g_Rng.GetRandomF32Signed() * RADIAL_TRAIL_UV_DRIFT;

    angle = -ZUN_PI;
    currentVertex = ownedData->vertices;
    currentVertex->position = this->position + this->positionOffset;
    currentVertex->rhw = 1.0f;
    currentVertex->uv.x = 0.5f;
    currentVertex->uv.y = 0.5f;
    currentVertex++;

    radialVelocity = g_Rng.GetRandomF32Signed() * RADIAL_TRAIL_VELOCITY_LIMIT;
    for (i = RADIAL_TRAIL_FIRST_RING_VERTEX; i < RADIAL_TRAIL_CLOSING_VERTEX; i++)
    {
        if (angle >= ZUN_PI)
            angle -= ZUN_2PI;

        currentVertex->rhw = 1.0f;
        direction.FromAngleMagnitude(angle, 0.5f);
        currentVertex->uv.x = direction.x + 0.5f;
        currentVertex->uv.y = direction.y + 0.5f;
        currentVertex->position.z = 0.0f;

        ownedData->radii[i] = g_Rng.GetRandomF32Signed() * RADIAL_TRAIL_RADIUS_SCATTER + RADIAL_TRAIL_RADIUS;
        ownedData->radialVelocities[i] = radialVelocity;
        radialVelocity += g_Rng.GetRandomF32Signed() * RADIAL_TRAIL_VELOCITY_STEP;
        if (radialVelocity < -RADIAL_TRAIL_VELOCITY_LIMIT)
            radialVelocity = -RADIAL_TRAIL_VELOCITY_LIMIT;
        else if (radialVelocity > RADIAL_TRAIL_VELOCITY_LIMIT)
            radialVelocity = RADIAL_TRAIL_VELOCITY_LIMIT;

        currentVertex->position.FromAngleMagnitude(angle, ownedData->radii[i]);
        currentVertex->position += this->position + this->positionOffset;
        currentVertex++;
        angle += ZUN_2PI / RADIAL_TRAIL_RING_VERTEX_COUNT;
    }

    return ZUN_SUCCESS;
}

ZunResult __fastcall UpdatePulsingRadialTrail(AnmVm *vm)
{
    f32 angle;
    f32 vertexAngleStep;
    AnmVertex *outputVertex;
    PulsingRadialTrailData *trailState;
    i32 i;

    trailState = static_cast<PulsingRadialTrailData *>(vm->ownedRenderData);
    vertexAngleStep = ZUN_2PI / RADIAL_TRAIL_RING_VERTEX_COUNT;
    angle = -ZUN_PI;
    outputVertex = trailState->vertices;

    outputVertex->position = vm->position + vm->positionOffset;
    outputVertex->uv.x += trailState->uvVelocity.x;
    if (outputVertex->uv.x < 0.0f)
    {
        for (i32 j = 0; j < RADIAL_TRAIL_FAN_VERTEX_COUNT;
             j++)
            trailState->vertices[j].uv.x += 1.0f;
    }
    // Retail uses X for both axes; initialization still draws RNG for Y.
    outputVertex->uv.y += trailState->uvVelocity.x;
    if (outputVertex->uv.y < 0.0f)
    {
        for (i32 j = 0; j < RADIAL_TRAIL_FAN_VERTEX_COUNT;
             j++)
            trailState->vertices[j].uv.y += 1.0f;
    }
    outputVertex->diffuse.color = vm->color1.color;
    outputVertex++;

    for (i = RADIAL_TRAIL_FIRST_RING_VERTEX; i < RADIAL_TRAIL_CLOSING_VERTEX; i++)
    {
        outputVertex->uv.x += trailState->uvVelocity.x;
        if (outputVertex->uv.x < 0.0f)
        {
            for (i32 j = 0; j < RADIAL_TRAIL_FAN_VERTEX_COUNT;
                 j++)
                trailState->vertices[j].uv.x += 1.0f;
        }
        outputVertex->uv.y += trailState->uvVelocity.x;
        if (outputVertex->uv.y < 0.0f)
        {
            for (i32 j = 0; j < RADIAL_TRAIL_FAN_VERTEX_COUNT;
                 j++)
                trailState->vertices[j].uv.y += 1.0f;
        }

        outputVertex->diffuse.color = vm->color1.color;
        outputVertex->diffuse.a = 0;
        trailState->radii[i] += trailState->radialVelocities[i];
        outputVertex->position.FromAngleMagnitude(
            angle, trailState->radii[i]);
        outputVertex->position += vm->position + vm->positionOffset;
        outputVertex++;
        angle += vertexAngleStep;
    }

    *outputVertex = trailState->vertices[RADIAL_TRAIL_FIRST_RING_VERTEX];
    return ZUN_SUCCESS;
}

ZunResult __fastcall DrawPulsingRadialTrail(AnmVm *vm)
{
    PulsingRadialTrailData *data;

    data = static_cast<PulsingRadialTrailData *>(vm->ownedRenderData);
    g_AnmManager->DrawTriangleFan(vm, data->vertices, RADIAL_TRAIL_FAN_VERTEX_COUNT);
    return ZUN_SUCCESS;
}

} // namespace th095
