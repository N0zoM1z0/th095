#include "AnmManager.hpp"

namespace th095
{

enum
{
    RADIAL_TRAIL_FIRST_RING_VERTEX = 1, // Vertex zero is the fan center.
    RADIAL_TRAIL_RING_VERTEX_COUNT = 31,
    RADIAL_TRAIL_CLOSING_VERTEX = RADIAL_TRAIL_FIRST_RING_VERTEX + RADIAL_TRAIL_RING_VERTEX_COUNT,
    RADIAL_TRAIL_FAN_VERTEX_COUNT = RADIAL_TRAIL_CLOSING_VERTEX + 1
};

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

// These backing identifiers reproduce the target's VC7.1 local allocation
// order without relying on the patched TH08 var_order frontend.
#define data restartCommandProcessingLocal05
#define direction averagedPanLocal12
#define i iLocal11
#define vertex commandCursorLocal02
#define radialVelocity soundIndexLocal01
#define angle jLocal00
ZunResult AnmVm::InitializePulsingRadialTrail()
{
    PulsingRadialTrailData *data;
    AnmVertex *vertex;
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

    data = static_cast<PulsingRadialTrailData *>(this->ownedRenderData);
    data->uvVelocity.x = g_Rng.GetRandomF32Signed() * (1.0f / 120.0f);
    data->uvVelocity.y = g_Rng.GetRandomF32Signed() * (1.0f / 120.0f);

    angle = -ZUN_PI;
    vertex = data->vertices;
    vertex->position = this->position + this->positionOffset;
    vertex->rhw = 1.0f;
    vertex->uv.x = 0.5f;
    vertex->uv.y = 0.5f;
    vertex++;

    radialVelocity = g_Rng.GetRandomF32Signed() * (1.0f / 15.0f);
    for (i = RADIAL_TRAIL_FIRST_RING_VERTEX; i < RADIAL_TRAIL_CLOSING_VERTEX; i++)
    {
        if (angle >= ZUN_PI)
            angle -= ZUN_2PI;

        vertex->rhw = 1.0f;
        direction.FromAngleMagnitude(angle, 0.5f);
        vertex->uv.x = direction.x + 0.5f;
        vertex->uv.y = direction.y + 0.5f;
        vertex->position.z = 0.0f;

        data->radii[i] = g_Rng.GetRandomF32Signed() * 8.0f + 80.0f;
        data->radialVelocities[i] = radialVelocity;
        radialVelocity += g_Rng.GetRandomF32Signed() * (1.0f / 30.0f);
        if (radialVelocity < -(1.0f / 15.0f))
            radialVelocity = -(1.0f / 15.0f);
        else if (radialVelocity > (1.0f / 15.0f))
            radialVelocity = (1.0f / 15.0f);

        vertex->position.FromAngleMagnitude(angle, data->radii[i]);
        vertex->position += this->position + this->positionOffset;
        vertex++;
        angle += ZUN_2PI / RADIAL_TRAIL_RING_VERTEX_COUNT;
    }

    return ZUN_SUCCESS;
}
#undef angle
#undef radialVelocity
#undef vertex
#undef i
#undef direction
#undef data

// Keep descriptive names in the recovered source while feeding VC7.1 the
// identifier/declaration order that reproduces the target's nine local slots.
#define trailI vertex
#define trailData i
#define trailVertex firstVWrapIndex
#define trailAngleStep firstUWrapIndex
#define trailAngle uWrapIndex
#define trailFirstUWrapIndex vWrapIndex
#define trailFirstVWrapIndex angle
#define trailUWrapIndex data
#define trailVWrapIndex angleStep
ZunResult __fastcall UpdatePulsingRadialTrail(AnmVm *vm)
{
    i32 trailI;
    AnmVertex *trailVertex;
    PulsingRadialTrailData *trailData;
    f32 trailAngleStep;
    f32 trailAngle;
    i32 trailFirstUWrapIndex;
    i32 trailFirstVWrapIndex;
    i32 trailUWrapIndex;
    i32 trailVWrapIndex;

    trailData = static_cast<PulsingRadialTrailData *>(vm->ownedRenderData);
    trailAngleStep = ZUN_2PI / RADIAL_TRAIL_RING_VERTEX_COUNT;
    trailAngle = -ZUN_PI;
    trailVertex = trailData->vertices;

    trailVertex->position = vm->position + vm->positionOffset;
    trailVertex->uv.x += trailData->uvVelocity.x;
    if (trailVertex->uv.x < 0.0f)
    {
        for (trailFirstUWrapIndex = 0; trailFirstUWrapIndex < RADIAL_TRAIL_FAN_VERTEX_COUNT;
             trailFirstUWrapIndex++)
            trailData->vertices[trailFirstUWrapIndex].uv.x += 1.0f;
    }
    // Retail uses X for both axes; initialization still draws RNG for Y.
    trailVertex->uv.y += trailData->uvVelocity.x;
    if (trailVertex->uv.y < 0.0f)
    {
        for (trailFirstVWrapIndex = 0; trailFirstVWrapIndex < RADIAL_TRAIL_FAN_VERTEX_COUNT;
             trailFirstVWrapIndex++)
            trailData->vertices[trailFirstVWrapIndex].uv.y += 1.0f;
    }
    trailVertex->diffuse.color = vm->color1.color;
    trailVertex++;

    for (trailI = RADIAL_TRAIL_FIRST_RING_VERTEX; trailI < RADIAL_TRAIL_CLOSING_VERTEX; trailI++)
    {
        trailVertex->uv.x += trailData->uvVelocity.x;
        if (trailVertex->uv.x < 0.0f)
        {
            for (trailUWrapIndex = 0; trailUWrapIndex < RADIAL_TRAIL_FAN_VERTEX_COUNT;
                 trailUWrapIndex++)
                trailData->vertices[trailUWrapIndex].uv.x += 1.0f;
        }
        trailVertex->uv.y += trailData->uvVelocity.x;
        if (trailVertex->uv.y < 0.0f)
        {
            for (trailVWrapIndex = 0; trailVWrapIndex < RADIAL_TRAIL_FAN_VERTEX_COUNT;
                 trailVWrapIndex++)
                trailData->vertices[trailVWrapIndex].uv.y += 1.0f;
        }

        trailVertex->diffuse.color = vm->color1.color;
        trailVertex->diffuse.a = 0;
        trailData->radii[trailI] += trailData->radialVelocities[trailI];
        trailVertex->position.FromAngleMagnitude(
            trailAngle, trailData->radii[trailI]);
        trailVertex->position += vm->position + vm->positionOffset;
        trailVertex++;
        trailAngle += trailAngleStep;
    }

    *trailVertex = trailData->vertices[RADIAL_TRAIL_FIRST_RING_VERTEX];
    return ZUN_SUCCESS;
}
#undef trailVWrapIndex
#undef trailUWrapIndex
#undef trailFirstVWrapIndex
#undef trailFirstUWrapIndex
#undef trailAngle
#undef trailAngleStep
#undef trailVertex
#undef trailData
#undef trailI

ZunResult __fastcall DrawPulsingRadialTrail(AnmVm *vm)
{
    PulsingRadialTrailData *data;

    data = static_cast<PulsingRadialTrailData *>(vm->ownedRenderData);
    g_AnmManager->DrawTriangleFan(vm, data->vertices, RADIAL_TRAIL_FAN_VERTEX_COUNT);
    return ZUN_SUCCESS;
}

} // namespace th095
