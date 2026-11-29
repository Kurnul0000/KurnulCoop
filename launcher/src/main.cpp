#include <windows.h>
#include "../resource.h"
#include <commctrl.h>
#include <cstdint>
#include <cstdio>
#include <string>
#include "clipboard.h"
#include "launcher.h"
#include "registry.h"
#include "../../shared/player_code.h"
#include "../../shared/config.h"
#include "characters.h"
#include "preview.h"

#ifdef _MSC_VER
#pragma comment(linker, \
    "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

static std::string g_playerCode;
static gta::ImgArchive g_img;
static gta::ImgArchive g_playerImg;
static bool g_hasPlayerImg = false;
static bool g_hasGameFiles = false;
static std::vector<Character> g_characters;
static SkinPreview g_preview;

static std::string GetText(HWND hDlg, int id)
{
    char buffer[512]{};
    GetDlgItemTextA(hDlg, id, buffer, sizeof(buffer));
    std::string s = buffer;
    size_t b = s.find_first_not_of(" \t\r\n");
    size_t e = s.find_last_not_of(" \t\r\n");
    return b == std::string::npos ? "" : s.substr(b, e - b + 1);
}

static std::string LoadField(const char* field)
{
    char buffer[512]{};
    return Registry::GetField(buffer, sizeof(buffer), field) ? std::string(buffer) : std::string();
}

static void SetStatus(HWND hDlg, const std::string& text)
{
    SetDlgItemTextA(hDlg, IDC_LABEL_STATUS, text.c_str());
}

// same rules the server applies to nicknames
static bool IsValidNickname(const std::string& name, std::string& why)
{
    if (name.empty())
    {
        why = "Pick a nickname first.";
        return false;
    }
    if (name.size() > Config::MAX_NICKNAME_LENGTH)
    {
        why = "Nickname is too long (max " + std::to_string(Config::MAX_NICKNAME_LENGTH) + " characters).";
        return false;
    }
    for (char c : name)
    {
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
                  c == '[' || c == ']';
        if (!ok)
        {
            why = "Nicknames can only use letters, numbers, _ [ and ].";
            return false;
        }
    }
    return true;
}

// The mod needs GTA:SA v1.0 US. Some folders have more than one exe (e.g. GTA_SA.EXE next to a
// newer gta_sa.exe), and on Wine those are two different files, so check what each one really is.
static bool IsGameV10US(const char* path)
{
    FILE* f = fopen(path, "rb");
    if (!f)
        return false;

    bool result = false;
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS32 nt{};
    if (fread(&dos, sizeof(dos), 1, f) == 1 && dos.e_magic == IMAGE_DOS_SIGNATURE &&
        fseek(f, dos.e_lfanew, SEEK_SET) == 0 && fread(&nt, sizeof(nt), 1, f) == 1 && nt.Signature == IMAGE_NT_SIGNATURE)
    {
        const uint32_t va = 0x82457C;  // holds 0x94BF only in v1.0 US
        uint32_t rva = va - nt.OptionalHeader.ImageBase;
        long sectionsAt = dos.e_lfanew + offsetof(IMAGE_NT_HEADERS32, OptionalHeader) + nt.FileHeader.SizeOfOptionalHeader;
        for (int i = 0; i < nt.FileHeader.NumberOfSections; i++)
        {
            IMAGE_SECTION_HEADER sec{};
            fseek(f, sectionsAt + i * (long)sizeof(sec), SEEK_SET);
            if (fread(&sec, sizeof(sec), 1, f) != 1)
                break;
            if (rva >= sec.VirtualAddress && rva + 4 <= sec.VirtualAddress + sec.SizeOfRawData)
            {
                uint32_t value = 0;
                fseek(f, sec.PointerToRawData + (rva - sec.VirtualAddress), SEEK_SET);
                if (fread(&value, 4, 1, f) == 1)
                    result = value == 0x94BF;
                break;
            }
        }
    }
    fclose(f);
    return result;
}

static std::string FindGameExe()
{
    const char* candidates[] = {"gta_sa.exe", "GTA_SA.EXE", "gta_sa_1.0.exe", "gta_sa_compact.exe"};
    for (const char* c : candidates)
    {
        if (IsGameV10US(c))
            return c;
    }

    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA("*.exe", &fd);
    if (h != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (IsGameV10US(fd.cFileName))
            {
                FindClose(h);
                return fd.cFileName;
            }
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    return "";
}

static std::string Quote(const std::string& s)
{
    // passwords and links never contain quotes in practice, strip them just in case
    std::string out = "\"";
    for (char c : s)
        if (c != '"')
            out += c;
    return out + "\"";
}

static void ShowCharacter(size_t index)
{
    if (!g_hasGameFiles || index >= g_characters.size())
        return;
    const Character& c = g_characters[index];
    gta::Model model;
    std::map<std::string, gta::Image> textures;
    if (LoadCharacterModel(g_img, g_hasPlayerImg ? &g_playerImg : nullptr, c, model, textures))
        g_preview.SetModel(std::move(model), std::move(textures));
    else
        g_preview.Clear("Couldn't read " + c.dff + ".dff");
}

static std::string SelectedSkin(HWND hDlg)
{
    LRESULT sel = SendDlgItemMessage(hDlg, IDC_LIST_SKINS, LB_GETCURSEL, 0, 0);
    if (sel == LB_ERR)
        return "cj";
    size_t index = (size_t)SendDlgItemMessage(hDlg, IDC_LIST_SKINS, LB_GETITEMDATA, sel, 0);
    return index < g_characters.size() ? g_characters[index].skin : "cj";
}

static void InitCharacters(HWND hDlg)
{
    RECT area;
    GetWindowRect(GetDlgItem(hDlg, IDC_PREVIEW_AREA), &area);
    MapWindowPoints(nullptr, hDlg, (POINT*)&area, 2);
    g_preview.Create(hDlg, area.left, area.top, area.right - area.left, area.bottom - area.top);

    g_hasGameFiles = g_img.Open("models\\gta3.img");
    g_hasPlayerImg = g_playerImg.Open("models\\player.img");
    if (!g_hasGameFiles)
    {
        SendDlgItemMessageA(hDlg, IDC_LIST_SKINS, LB_ADDSTRING, 0, (LPARAM) "CJ");
        SendDlgItemMessage(hDlg, IDC_LIST_SKINS, LB_SETCURSEL, 0, 0);
        g_preview.Clear("Put the launcher in your GTA San Andreas folder to pick a character.");
        return;
    }

    g_characters = BuildCharacterList(g_img, "data\\peds.ide");
    std::string saved = LoadField("Skin");
    int select = 0;
    for (size_t i = 0; i < g_characters.size(); i++)
    {
        LRESULT row = SendDlgItemMessageA(hDlg, IDC_LIST_SKINS, LB_ADDSTRING, 0, (LPARAM)g_characters[i].label.c_str());
        SendDlgItemMessage(hDlg, IDC_LIST_SKINS, LB_SETITEMDATA, row, (LPARAM)i);
        if (g_characters[i].skin == saved)
            select = (int)row;
    }
    SendDlgItemMessage(hDlg, IDC_LIST_SKINS, LB_SETCURSEL, select, 0);
    ShowCharacter((size_t)SendDlgItemMessage(hDlg, IDC_LIST_SKINS, LB_GETITEMDATA, select, 0));
}

static void OnPlay(HWND hDlg)
{
    std::string name = GetText(hDlg, IDC_EDIT_NAME);
    std::string server = GetText(hDlg, IDC_EDIT_SERVER);
    std::string password = GetText(hDlg, IDC_EDIT_PASSWORD);
    bool hosting = IsDlgButtonChecked(hDlg, IDC_CHECK_HOST) == BST_CHECKED;

    std::string why;
    if (!IsValidNickname(name, why))
    {
        SetStatus(hDlg, why);
        return;
    }

    Registry::SetField(name.c_str(), "Nickname");
    Registry::SetField(server.c_str(), "Server");
    Registry::SetField(password.c_str(), "RoomPassword");
    Registry::SetField(hosting ? "1" : "0", "Hosting");

    if (!hosting && server.empty())
    {
        SetStatus(hDlg, "Paste the link (or IP) the host sent you, or tick \"I'm hosting\".");
        return;
    }
    std::string skin = SelectedSkin(hDlg);
    Registry::SetField(skin.c_str(), "Skin");

    std::string exe = FindGameExe();
    if (exe.empty())
    {
        SetStatus(hDlg, "");
        MessageBoxA(hDlg,
            "Couldn't find GTA San Andreas v1.0 US in this folder.\n\n"
            "Put the launcher in your game folder. The mod only works with the v1.0 US exe; "
            "Steam/Rockstar Launcher versions need a downgrader first.",
            "CoopAndreas Launcher", MB_ICONERROR | MB_OK);
        return;
    }

    std::string cmd = Quote(exe) + " --coop -name " + Quote(name) + " -code " + g_playerCode + " -skin " + skin;
    if (hosting)
        cmd += " -host -server 127.0.0.1";  // our own server, no password needed from this PC
    else
    {
        cmd += " -server " + Quote(server);
        if (!password.empty())
            cmd += " -password " + Quote(password);
    }

    SetStatus(hDlg, hosting ? "Starting the game... press Start Game, then pick New Game or Load Game."
                            : "Starting the game... press Start Game and you'll join right away.");
    Launcher::LaunchProcess(cmd);
}

INT_PTR CALLBACK DialogProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
        case WM_INITDIALOG:
        {
            HINSTANCE hInstance = GetModuleHandle(NULL);
            HICON hIconSmall = (HICON)LoadImage(hInstance, MAKEINTRESOURCE(IDI_ICON1), IMAGE_ICON,
                GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
            HICON hIconBig = (HICON)LoadImage(hInstance, MAKEINTRESOURCE(IDI_ICON1), IMAGE_ICON,
                GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR);
            SendMessage(hDlg, WM_SETICON, ICON_SMALL, (LPARAM)hIconSmall);
            SendMessage(hDlg, WM_SETICON, ICON_BIG, (LPARAM)hIconBig);

            SendDlgItemMessage(hDlg, IDC_EDIT_NAME, EM_LIMITTEXT, Config::MAX_NICKNAME_LENGTH, 0);
            SendDlgItemMessage(hDlg, IDC_EDIT_PASSWORD, EM_LIMITTEXT, Config::MAX_ROOM_PASSWORD_LENGTH, 0);

            SetDlgItemTextA(hDlg, IDC_EDIT_NAME, LoadField("Nickname").c_str());
            SetDlgItemTextA(hDlg, IDC_EDIT_SERVER, LoadField("Server").c_str());
            SetDlgItemTextA(hDlg, IDC_EDIT_PASSWORD, LoadField("RoomPassword").c_str());
            if (LoadField("Hosting") == "1")
            {
                CheckDlgButton(hDlg, IDC_CHECK_HOST, BST_CHECKED);
                EnableWindow(GetDlgItem(hDlg, IDC_EDIT_SERVER), FALSE);
                EnableWindow(GetDlgItem(hDlg, IDC_EDIT_PASSWORD), FALSE);
            }

            InitCharacters(hDlg);

            // the first time, this shows the "your player code is ..." message box
            ShowWindow(hDlg, SW_SHOW);
            g_playerCode = PlayerCode::GetOrCreate(hDlg);
            SetDlgItemTextA(hDlg, IDC_EDIT_CODE, g_playerCode.c_str());
            return (INT_PTR)TRUE;
        }
        case WM_COMMAND:
        {
            if (LOWORD(wParam) == IDC_CHECK_HOST)
            {
                BOOL hosting = IsDlgButtonChecked(hDlg, IDC_CHECK_HOST) == BST_CHECKED;
                EnableWindow(GetDlgItem(hDlg, IDC_EDIT_SERVER), !hosting);
                EnableWindow(GetDlgItem(hDlg, IDC_EDIT_PASSWORD), !hosting);
            }
            else if (LOWORD(wParam) == IDC_LIST_SKINS && HIWORD(wParam) == LBN_SELCHANGE)
            {
                LRESULT sel = SendDlgItemMessage(hDlg, IDC_LIST_SKINS, LB_GETCURSEL, 0, 0);
                if (sel != LB_ERR)
                    ShowCharacter((size_t)SendDlgItemMessage(hDlg, IDC_LIST_SKINS, LB_GETITEMDATA, sel, 0));
            }
            else if (LOWORD(wParam) == IDC_BTN_COPYCODE)
            {
                Clipboard::CopyText(g_playerCode);
                SetStatus(hDlg, "Player code copied.");
            }
            else if (LOWORD(wParam) == ID_BTNLAUNCH || LOWORD(wParam) == IDOK)
            {
                OnPlay(hDlg);
            }
            else if (LOWORD(wParam) == IDCANCEL)
            {
                EndDialog(hDlg, 0);
            }
            break;
        }
        case WM_CLOSE:
        {
            EndDialog(hDlg, 0);
            return (INT_PTR)TRUE;
        }
    }
    return (INT_PTR)FALSE;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int)
{
    // work from the launcher's folder so the game exe is found however we were started
    char path[MAX_PATH];
    GetModuleFileNameA(NULL, path, MAX_PATH);
    if (char* slash = strrchr(path, '\\'))
    {
        *slash = '\0';
        SetCurrentDirectoryA(path);
    }

    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);

    // developer check: LaunchCoopAndreas.exe --render-preview <skin> <out.bmp> [yaw]
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv && argc >= 4 && wcscmp(argv[1], L"--render-preview") == 0)
    {
        char skin[64], out[MAX_PATH];
        WideCharToMultiByte(CP_ACP, 0, argv[2], -1, skin, sizeof(skin), nullptr, nullptr);
        WideCharToMultiByte(CP_ACP, 0, argv[3], -1, out, sizeof(out), nullptr, nullptr);
        float yaw = argc >= 5 ? (float)_wtof(argv[4]) : 20.0f;
        HWND host = CreateWindowExA(0, "STATIC", "preview", WS_POPUP | WS_VISIBLE, 0, 0, 300, 520, nullptr, nullptr, hInstance, nullptr);
        g_preview.Create(host, 0, 0, 300, 520);
        int rc = 1;
        g_hasPlayerImg = g_playerImg.Open("models\\player.img");
        if (g_img.Open("models\\gta3.img"))
        {
            for (auto& c : BuildCharacterList(g_img, "data\\peds.ide"))
            {
                gta::Model model;
                std::map<std::string, gta::Image> textures;
                if (c.skin == skin &&
                    LoadCharacterModel(g_img, g_hasPlayerImg ? &g_playerImg : nullptr, c, model, textures))
                {
                    g_preview.SetModel(std::move(model), std::move(textures));
                    rc = g_preview.RenderToBmp(out, yaw) ? 0 : 1;
                }
            }
        }
        return rc;
    }
    if (argv)
        LocalFree(argv);

    DialogBoxParam(hInstance, MAKEINTRESOURCE(IDD_DIALOG1), nullptr, DialogProc, 0);
    return 0;
}
