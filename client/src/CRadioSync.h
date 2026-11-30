#pragma once

// Riding with someone: the driver picks the radio station, the passengers hear the same one.
class CRadioSync
{
public:
    static void Process();  // every frame
    static void HandlePacket(Packets::Vehicles::VehicleRadio* packet);
};
