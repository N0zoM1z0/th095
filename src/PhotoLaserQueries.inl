// FUNCTION: TH095 0x0041E750.
// The shallow-local rank mirrors the exact CheckCollision prefix. The inner
// half-size vector is deliberately reused as the maximum bound after minimum
i32 TH095_PHOTO_LASER_TYPE::CountPhotoTargets(
    Float3 *position, Float3 *size, i32 capture)
{
    Float3 stepTarget;
    i32 indexTarget;
    Float3 minimumTarget;
    i32 photoTargetCount;
    Float3 sampleTarget;

    photoTargetCount = 0;
    indexTarget = 0;
    {
        f32 sampleDistance = PHOTO_LASER_SAMPLE_HALF_SPACING;
        Float3 halfSizeThenMaximum;

        halfSizeThenMaximum = *size / 2.0f;
        minimumTarget = *position - halfSizeThenMaximum;
        halfSizeThenMaximum = *position + halfSizeThenMaximum;
        stepTarget.z = 0.0f;
        stepTarget.FromAngleMagnitude(this->angle, PHOTO_LASER_SAMPLE_HALF_SPACING);
        sampleTarget =
            this->position + stepTarget;
        stepTarget += stepTarget;

        while (sampleDistance + PHOTO_LASER_SAMPLE_HALF_SPACING < this->length)
        {
            if (sampleTarget.x < minimumTarget.x ||
                sampleTarget.x > halfSizeThenMaximum.x ||
                sampleTarget.y < minimumTarget.y ||
                sampleTarget.y > halfSizeThenMaximum.y)
            {
            }
            else
            {
                photoTargetCount++;
            }
            sampleTarget += stepTarget;
            sampleDistance += PHOTO_LASER_SAMPLE_SPACING;
            indexTarget++;
        }
    }
    return photoTargetCount;
}

i32 TH095_PHOTO_LASER_TYPE::CountNearbyTargets(
    Float3 *position, f32 radius)
{
    Float3 localOffset;
    Float3 nearbyDifference =
        *position - this->position;
    Float3 nearbyDelta = nearbyDifference;
    Rotate(&localOffset, &nearbyDelta, -this->angle);

    nearbyDelta.x = localOffset.x - radius;
    nearbyDelta.y = localOffset.y - radius;
    localOffset.x += radius;
    localOffset.y += radius;

    if (nearbyDelta.x > this->length ||
        this->width / 2.0f < nearbyDelta.y ||
        localOffset.x < 0.0f ||
        localOffset.y < -this->width / 2.0f)
    {
        return 0;
    }
    return PHOTO_LASER_NEARBY_TARGET_COUNT;
}
