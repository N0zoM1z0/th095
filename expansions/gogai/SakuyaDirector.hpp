#ifndef GOGAI_SAKUYA_DIRECTOR_HPP
#define GOGAI_SAKUYA_DIRECTOR_HPP

namespace th095
{
 struct PhotoEnemy;
struct EclRawInstruction;

void __fastcall GogaiSakuyaTick(PhotoEnemy *enemy, EclRawInstruction *instruction);
void __fastcall GogaiSakuyaReset(PhotoEnemy *enemy, EclRawInstruction *instruction);

// Observation-only state for development probes; never a gameplay input.
struct GogaiSakuyaTelemetry
{
    int ticks, normalFrame, freezeFrame, nativeFrozen;
    int stops, evasionCooldown, activeGhosts, knivesCreated, frozenKnivesCreated;
    float subjectX, subjectY, destinationX, destinationY;
    int pose, poseChanges, poseMask, curvedKnives;
    float sampleX, sampleY;
    int sceneId, stopKind, volleys, blinks, rewriteStops, redirectedKnives, activeRedirects;
    float redirectBlend;
    int chargeActive, chargeVms, bursts, ricochetKnives, spinTicks, castPhase, handSprite;
    float chargeProgress, armAngle;
};
typedef char GogaiSakuyaTelemetrySizeIs144[(sizeof(GogaiSakuyaTelemetry)==144)?1:-1];
extern GogaiSakuyaTelemetry g_GogaiSakuyaTelemetry;
}
#endif
