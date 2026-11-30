#pragma once
#include "../CCustomCommand.h"
// Coop.AnnounceWinner(char): "<nickname> won the race!" on everyone's screen (host only)
class CCommandAnnounceWinner : public CCustomCommand
{
	void Process(CRunningScript* script) override;
};
