#ifndef TH095_ANM_VM_ID_HPP
#define TH095_ANM_VM_ID_HPP

#include "inttypes.hpp"
#include <stddef.h>

namespace th095
{

struct AnmVm;

struct AnmVmId;

// Stored handles have no constructor. The member lookup may clear the slot;
// AnmManager::GetVm takes its argument by value and cannot clear it.
struct AnmVmIdStorage
{
    u32 value;

    i32 operator==(AnmVmId other) const;
    AnmVm *GetVm();
    void SetInterrupt(i32 interrupt);

    u32 operator++(int)
    {
        return this->value++;
    }
};

struct AnmVmId : AnmVmIdStorage
{
    AnmVmId()
    {
        this->value = 0;
    }

    explicit AnmVmId(const AnmVmIdStorage &storage) : AnmVmIdStorage(storage)
    {
    }

    i32 operator==(AnmVmId other)
    {
        return this->value == other.value;
    }

    i32 operator==(i32 other) const
    {
        return this->value == static_cast<u32>(other);
    }

    operator i32() const
    {
        return static_cast<i32>(this->value);
    }

    AnmVmId &operator=(i32 value)
    {
        this->value = static_cast<u32>(value);
        return *this;
    }

    void SetSprite(i32 spriteIndex);
};

inline i32 AnmVmIdStorage::operator==(AnmVmId other) const
{
    return this->value == other.value;
}

typedef char AnmVmIdStorageLayout[
    (sizeof(AnmVmIdStorage) == 4 && offsetof(AnmVmIdStorage, value) == 0) ? 1 : -1];
typedef char AnmVmIdSizeIs4[(sizeof(AnmVmId) == 4) ? 1 : -1];

} // namespace th095

#endif
