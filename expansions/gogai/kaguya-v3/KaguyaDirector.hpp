#ifndef GOGAI_KAGUYA_DIRECTOR_HPP
#define GOGAI_KAGUYA_DIRECTOR_HPP
namespace th095 {
 struct PhotoEnemy;
struct EclRawInstruction;
void __fastcall GogaiKaguyaTick(PhotoEnemy *,EclRawInstruction *);
void __fastcall GogaiKaguyaReset(PhotoEnemy *,EclRawInstruction *);
// Development observation only; no field is an input to the choreography.
struct GogaiKaguyaTelemetry
{
    int ticks,normalFrame,cycle,sceneId,phase;
    int bulletsCreated,lasersCreated,delayedCreated,bounceCreated,chargeVms;
    int pose,handSprite,poseMask,patternsSeen,activeLasers;
    float x,y,targetX,targetY,chargeProgress,rotaryAngle;
    int bursts,spinTicks,heldJewels,spawnSerial;
    int motionMask,sourceMask,peakBirthBatch,nativeChildBullets;
    int gravityBullets,returnBullets,fissionParents,lockedLances;
    float emitterX[8],emitterY[8];
};
typedef char GogaiKaguyaTelemetrySizeIs196[(sizeof(GogaiKaguyaTelemetry)==196)?1:-1];
extern GogaiKaguyaTelemetry g_GogaiKaguyaTelemetry;
}
#endif
