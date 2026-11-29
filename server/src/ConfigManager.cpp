#include "ConfigManager.h"

void CConfigManager::Init()
{
	if (!HasConfigExists())
	{
		CreateConfig();
	}

	ms_pReader = new INIReader(ms_sConfigPath);
}

bool CConfigManager::HasConfigExists()
{
	std::ifstream file(ms_sConfigPath);
	return file.good();
}

void CConfigManager::CreateConfig()
{
	std::ofstream file(ms_sConfigPath);

	if (!file)
	{
		printf("[ERROR]: Couldn't create a server config file!\n");
		return;
	}

	file << "; CoopAndreas server settings\n\n";
	file << "port = " << Config::DEFAULT_PORT << "\n";
	file << "maxplayers = " << Config::MAX_SERVER_PLAYERS << "\n\n";
	file << "; room password players must enter: auto = new random one each start, none = no password\n";
	file << "password = auto\n\n";
	file << "; 1 = publish the server with a free Cloudflare quick tunnel and print a link for your friends\n";
	file << "; (same as starting the server with --tunnel). Needs cloudflared next to the server or in PATH.\n";
	file << "tunnel = 0\n";
	file << "; local port for the tunnel bridge (only cloudflared talks to it)\n";
	file << "tunnel_port = " << (Config::DEFAULT_PORT + 1) << "\n";
	file << "; full path to cloudflared if it isn't next to the server or in PATH\n";
	file << "cloudflared = \n";
}

uint16_t CConfigManager::GetConfigPort()
{
	return (uint16_t)ms_pReader->GetUnsigned("", "port", ms_umDefaultConfig.at("port"));
}

uint16_t CConfigManager::GetConfigMaxPlayers()
{
	return (uint16_t)ms_pReader->GetUnsigned("", "maxplayers", ms_umDefaultConfig.at("maxplayers"));
}
std::string CConfigManager::GetPassword()
{
	return ms_pReader->Get("", "password", "auto");
}

bool CConfigManager::GetTunnelEnabled()
{
	return ms_pReader->GetBoolean("", "tunnel", false);
}

uint16_t CConfigManager::GetTunnelPort()
{
	return (uint16_t)ms_pReader->GetUnsigned("", "tunnel_port", GetConfigPort() + 1);
}

std::string CConfigManager::GetCloudflaredPath()
{
	return ms_pReader->Get("", "cloudflared", "");
}
