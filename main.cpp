#include <mod/amlmod.h>
#include <mod/logger.h>
#include <mod/config.h>

MYMODCFG(net.trunkmusic.vehiclecontrol, Trunk Music & Vehicle Control, 0.1.2, TuNombre)

ON_MOD_LOAD()
{
    logger->SetTag("TrunkMusicVC");
    logger->Info("Trunk Music & Vehicle Control: base AML cargada.");
    logger->Info("Build objetivo: GTA SA 2.10 ARM64.");
}
