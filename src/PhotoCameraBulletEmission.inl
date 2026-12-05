// UpdateCharge passes its own return slot for the focus effect (script 0x124).
// VC7.1 puts a discarded POD return in a different stack slot; assigning it
// instead adds a copy. Keep the supplied slot and bind canonical
// AnmLoaded::CreateVmAtWorld at 0x00445060.
namespace th095
{

struct PhotoWorldVmEmissionAdapter
{
    void CreateVmAtWorldInto(AnmVmIdStorage *output, i32 script, const Float3 *position);
};

} // namespace th095

#pragma comment(linker, "/alternatename:?CreateVmAtWorldInto@PhotoWorldVmEmissionAdapter@th095@@QAEXPAUAnmVmIdStorage@2@HPBUFloat3@2@@Z=?CreateVmAtWorld@AnmLoaded@th095@@QAE?AUAnmVmIdStorage@2@HPBUFloat3@2@@Z")

#define TH095_PHOTO_BULLET_SPAWN_WORLD(anm, output, script, position) \
    reinterpret_cast< ::th095::PhotoWorldVmEmissionAdapter *>(anm)->CreateVmAtWorldInto( \
        output, script, position)
