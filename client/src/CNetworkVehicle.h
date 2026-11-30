#pragma once
class CNetworkVehicle
{
private:
	CNetworkVehicle() {}
public:
	vehicleid_t m_vehicleId{};
	CVehicle* m_pVehicle = nullptr;
	int m_nModelId = 0;
	char m_nPaintJob = -1;
	bool m_bSyncing = false;
	int8_t m_nHydraulicsRaised = -1; // -1 unknown, else the driver's last synced toggle (CHydraulicsSync)
	int16_t m_nRadioStation = -100;  // the driver's radio station, -100 = not heard yet (CRadioSync)
	unsigned char m_nCreatedBy;
	// a spawn whose model the streamer couldn't load yet (it can't while a cutscene is loading);
	// CNetworkVehicleManager::RetryPendingSpawns builds it once the model is there
	bool m_bPendingCreate = false;
	CVector m_vecPendingPos{};
	float m_fPendingRotation = 0.0f;
	unsigned char m_nPendingColor1 = 0, m_nPendingColor2 = 0;
	Packets::Vehicles::VehicleDriverUpdate m_playerDriverSnapshot{};
	CDamageManager m_oldDamageState{};

	~CNetworkVehicle();
	CNetworkVehicle(vehicleid_t vehicleid, int modelid, CVector pos, float rotation, unsigned char color1, unsigned char color2, unsigned char createdBy);
	bool CreateVehicle(vehicleid_t vehicleid, int modelid, CVector pos, float rotation, unsigned char color1, unsigned char color2);
	bool HasDriver();
	
	static CNetworkVehicle* CreateHosted(CVehicle* vehicle);
};

