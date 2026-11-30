#pragma once
#include "../CCustomCommand.h"
// Coop.AnnounceCheckpoint(char, passed, total): "<nickname>: checkpoint 3/12" for the other players (host only)
class CCommandAnnounceCheckpoint : public CCustomCommand
{
	void Process(CRunningScript* script) override;
};
