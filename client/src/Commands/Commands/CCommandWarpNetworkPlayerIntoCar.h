#pragma once
#include "../CCustomCommand.h"
// Coop.WarpNetworkPlayerIntoCar(player, car, seat): puts another player into a seat of a car
// (-1 = driver), done on their own game (host only)
class CCommandWarpNetworkPlayerIntoCar : public CCustomCommand
{
	void Process(CRunningScript* script) override;
};
