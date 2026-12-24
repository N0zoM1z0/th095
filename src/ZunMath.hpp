#pragma once
#include "inttypes.hpp"

#define ZUN_MIN(x, y) ((x) < (y) ? (x) : (y))
#define ZUN_MAX(x, y) ((x) > (y) ? (x) : (y))
#define ZUN_PI ((f32)(3.14159265358979323846))
#define ZUN_2PI ((f32)(ZUN_PI * 2.0f))
#define ZUN_HALF_PI ((f32)(ZUN_PI / 2.0f))
#define ZUN_QUARTER_PI ((f32)(ZUN_PI / 4.0f))
#define ZUN_3_QUARTER_PI ((f32)(ZUN_PI * 0.75f))
// Angle normalization gives up after this many full turns.
#define ANGLE_NORMALIZE_MAX_WRAPS 32

namespace th095
{

inline void IncrementIfBelow(u32 *value, u32 threshold)
{
    if (*value < threshold)
    {
        (*value)++;
    }
}

/* ZUN name: FVector */
struct Float3
{
    Float3()
    {
    }

    Float3(float x, float y, float z)
    {
        this->x = x;
        this->y = y;
        this->z = z;
    }

    void FromAngleMagnitude(float angle, float magnitude);

    // FUNCTION: th08 0x40b460 FOLDED
    operator float *()
    {
        return (float *)this;
    }

    Float3 operator+(const Float3 &other) const
    {
        return Float3(this->x + other.x, this->y + other.y, this->z + other.z);
    }
    Float3 operator-(const Float3 &other) const
    {
        return Float3(this->x - other.x, this->y - other.y, this->z - other.z);
    }
    Float3 operator*(f32 scalar) const
    {
        return Float3(this->x * scalar, this->y * scalar, this->z * scalar);
    }

    Float3 operator/(f32 scalar) const
    {
        f32 inverse = 1.0f / scalar;
        return Float3(this->x * inverse, this->y * inverse,
                      this->z * inverse);
    }

    Float3 operator-() const
    {
        return Float3(-this->x, -this->y, -this->z);
    }

    Float3 *operator*=(f32 scalar)
    {
        this->x *= scalar;
        this->y *= scalar;
        this->z *= scalar;
        return this;
    }

    Float3 *operator/=(f32 scalar)
    {
        f32 inverse = 1.0f / scalar;
        this->x *= inverse;
        this->y *= inverse;
        this->z *= inverse;
        return this;
    }

    Float3 *operator+=(const Float3 &other)
    {
        this->x += other.x;
        this->y += other.y;
        this->z += other.z;

        return this;
    }

    Float3 *operator-=(const Float3 &other)
    {
        this->x -= other.x;
        this->y -= other.y;
        this->z -= other.z;

        return this;
    }

    float x;
    float y;
    float z;
};

/* ZUN name: FVector2 */
struct Float2
{
    float x;
    float y;
};

struct ZunRect
{
    f32 left;
    f32 top;
    f32 right;
    f32 bottom;
};

f32 AddNormalizeAngle(f32 a, f32 b);
void Rotate(Float3 *outVector, Float3 *point, f32 angle);

} // namespace th095
