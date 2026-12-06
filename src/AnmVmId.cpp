#include "AnmManager.hpp"
#include "AnmVmId.hpp"

namespace th095
{

AnmVm *AnmManager::GetVm(AnmVmIdStorage id)
{
    // Comparing stored IDs keeps the common equality path for zero and live IDs.
    const AnmVmIdStorage nullId = {0};

    if (id == nullId)
    {
        return NULL;
    }

    AnmVm *vm;
    vm = this->vmListHead;
    while (vm != NULL)
    {
        if (vm->id == id)
        {
            return vm;
        }
        vm = vm->next;
    }
    return NULL;
}

void AnmManager::SetInterrupt(AnmVmIdStorage id, i32 interrupt)
{
    AnmVm *vm = this->GetVm(id);
    if (vm != NULL)
    {
        vm->pendingInterrupt = (i16)interrupt;
    }
}

void AnmManager::MarkVmForDeletion(AnmVmIdStorage id)
{
    AnmVm *vm = this->GetVm(id);
    if (vm != NULL)
    {
        vm->pendingDeletion = true;
    }
}

void AnmManager::SetPosition(AnmVmIdStorage id, const Float3 *position)
{
    AnmVm *vm = this->GetVm(id);
    if (vm != NULL)
    {
        vm->positionOffset = *position;
    }
}

Float3 *AnmManager::GetPosition(AnmVmIdStorage id)
{
    AnmVm *vm = this->GetVm(id);
    return vm != NULL ? &vm->positionOffset : NULL;
}

void AnmManager::MarkVmsForDeletion(AnmLoaded *anmFile)
{
    AnmVm *next;
    AnmVm *vm;

    vm = this->vmListHead;
    while (vm != NULL)
    {
        next = vm->next;
        if (vm->anmFile == anmFile)
        {
            vm->pendingDeletion = true;
        }
        vm = next;
    }
}

AnmVm *AnmVmIdStorage::GetVm()
{
    AnmVm *vm = g_AnmManager->GetVm(*this);
    if (vm == NULL)
    {
        this->value = 0;
    }
    return vm;
}

void AnmVmIdStorage::SetInterrupt(i32 interrupt)
{
    g_AnmManager->SetInterrupt(*this, interrupt);
}

void AnmVmIdStorage::SetSprite(i32 spriteIndex)
{
    AnmVm *vm = g_AnmManager->GetVm(*this);
    if (vm != NULL)
    {
        AnmLoaded *anmFile = vm->anmFile;
        anmFile->SetSprite(vm, spriteIndex);
    }
}

} // namespace th095
