#pragma once

#include "inttypes.hpp"

// ZunTimer::previous value meaning that no tick has run yet.
#define ZUN_TIMER_NO_PREVIOUS (-999999)

namespace th095
{

struct ZunTimer
{
    i32 previous;
    f32 subFrame;
    i32 current;

    ZunTimer()
    {
        this->current = 0;
        this->previous = ZUN_TIMER_NO_PREVIOUS;
        this->subFrame = 0.0f;
    }

    void Initialize()
    {
        this->current = 0;
        this->previous = ZUN_TIMER_NO_PREVIOUS;
        this->subFrame = 0.0f;
    }

    void SetCurrent(i32 value)
    {
        this->current = value;
        this->subFrame = (f32)value;
        this->previous = ZUN_TIMER_NO_PREVIOUS;
    }

    i32 GetCurrent()
    {
        return this->current;
    }

    void Reset()
    {
        this->Initialize();
    }

    void Set(i32 value)
    {
        this->SetCurrent(value);
    }

    void operator=(i32 value)
    {
        this->SetCurrent(value);
    }

    operator i32()
    {
        return this->current;
    }

    operator f32()
    {
        return this->subFrame;
    }

    i32 Tick();
    void Add(f32 value);

    void Increment(i32 value)
    {
        this->Add((f32)value);
    }

    void Decrement(i32 value)
    {
        this->Add((f32)-value);
    }

    void operator++(int)
    {
        this->Tick();
    }

    void operator--(int)
    {
        this->Decrement(1);
    }

    void operator+=(f32 value)
    {
        this->Add(value);
    }

    void operator+=(i32 value)
    {
        this->Add((f32)value);
    }

    u32 operator==(i32 value) { return this->current == value; }
    u32 operator!=(i32 value) { return this->current != value; }
    u32 operator<(i32 value) { return this->current < value; }
    u32 operator<=(i32 value) { return this->current <= value; }
    u32 operator>(i32 value) { return this->current > value; }
    u32 operator>=(i32 value) { return this->current >= value; }
};

typedef char ZunTimerSizeIsC[(sizeof(ZunTimer) == 0xc) ? 1 : -1];

} // namespace th095
