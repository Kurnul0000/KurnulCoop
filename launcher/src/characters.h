#pragma once

// The list of characters the launcher offers, built from the player's own game files.

#include <string>
#include <vector>
#include "gtamodel.h"

struct Character
{
    std::string skin;     // what goes to the game: "cj", a peds.ide model name, or a story character name
    std::string label;    // shown in the list
    std::string dff, txd; // for the preview
    bool story = false;   // loaded as a special character in game
};

// Loads what the preview shows. CJ isn't one model: the game builds him from clothing parts in
// player.img and assigns their textures at runtime, so we do the same for his default outfit.
inline bool LoadCharacterModel(gta::ImgArchive& gta3, gta::ImgArchive* player, const Character& c, gta::Model& model,
    std::map<std::string, gta::Image>& textures)
{
    if (c.skin != "cj" || !player)
    {
        std::vector<uint8_t> dff, txd;
        if (!gta3.Read(c.dff + ".dff", dff) || !gta::ReadDff(dff, model))
            return false;
        if (gta3.Read(c.txd + ".txd", txd))
            gta::ReadTxd(txd, textures);
        return true;
    }

    // model, clothing texture, skin texture it is painted over ("" = none)
    static const char* parts[][3] = {{"head", "player_face", ""}, {"vest", "vest", "player_torso"},
        {"jeans", "jeansdenim", "player_legs"}, {"sneaker", "sneakerbincblk", "player_feet"}};
    for (auto& part : parts)
    {
        std::vector<uint8_t> dff, txd;
        gta::Model piece;
        std::map<std::string, gta::Image> pieceTex;
        if (!player->Read(std::string(part[0]) + ".dff", dff) || !gta::ReadDff(dff, piece))
            continue;
        if (player->Read(std::string(part[1]) + ".txd", txd))
            gta::ReadTxd(txd, pieceTex);

        std::string key = std::string("__") + part[0];
        if (!pieceTex.empty())
        {
            gta::Image tex = pieceTex.begin()->second;
            std::vector<uint8_t> skinTxd;
            std::map<std::string, gta::Image> skinTex;
            if (part[2][0] && player->Read(std::string(part[2]) + ".txd", skinTxd) && gta::ReadTxd(skinTxd, skinTex))
            {
                // the first texture is the normal body (others are the fat / muscular variants)
                const gta::Image& skin = skinTex.begin()->second;
                for (int y = 0; y < tex.height; y++)
                {
                    for (int x = 0; x < tex.width; x++)
                    {
                        uint8_t* c = &tex.rgba[((size_t)y * tex.width + x) * 4];
                        const uint8_t* b = &skin.rgba[((size_t)(y * skin.height / tex.height) * skin.width +
                                                          (size_t)(x * skin.width / tex.width)) * 4];
                        int a = c[3];
                        for (int k = 0; k < 3; k++)
                            c[k] = (uint8_t)((c[k] * a + b[k] * (255 - a)) / 255);
                        c[3] = 255;
                    }
                }
                tex.hasAlpha = false;
            }
            textures[key] = std::move(tex);
        }

        for (auto& mesh : piece.meshes)
        {
            for (auto& t : mesh.materialTextures)
                if (t.empty() || !pieceTex.count(t))
                    t = key;
            model.meshes.push_back(std::move(mesh));
        }
        model.minX = std::min(model.minX, piece.minX), model.maxX = std::max(model.maxX, piece.maxX);
        model.minY = std::min(model.minY, piece.minY), model.maxY = std::max(model.maxY, piece.maxY);
        model.minZ = std::min(model.minZ, piece.minZ), model.maxZ = std::max(model.maxZ, piece.maxZ);
    }
    return !model.meshes.empty();
}

inline std::vector<Character> BuildCharacterList(gta::ImgArchive& img, const std::string& pedsIdePath)
{
    std::vector<Character> list;
    list.push_back({"cj", "CJ (your own clothes)", "player", "player", false});

    static const char* story[][2] = {{"sweet", "Sweet"}, {"ryder", "Ryder"}, {"smoke", "Big Smoke"},
        {"cesar", "Cesar"}, {"kendl", "Kendl"}, {"ogloc", "OG Loc"}, {"tenpen", "Officer Tenpenny"},
        {"pulaski", "Officer Pulaski"}, {"hern", "Officer Hernandez"}, {"cat", "Catalina"}, {"wuzimu", "Woozie"},
        {"truth", "The Truth"}, {"torino", "Mike Toreno"}, {"tbone", "T-Bone Mendez"}, {"zero", "Zero"},
        {"maddogg", "Madd Dogg"}, {"jizzy", "Jizzy B"}, {"rose", "Rosie"}, {"maccer", "Maccer"}, {"paul", "Paul"},
        {"jethro", "Jethro"}, {"dwayne", "Dwayne"}, {"emmet", "Emmet"}, {"andre", "Andre"}, {"claude", "Claude"},
        {"forelli", "Forelli"}, {"sindaco", "Sindacco"}, {"suzie", "Su Xi Mu (Suzie)"}, {"smokev", "Big Smoke (vest)"},
        {"ryder2", "Ryder (disguise)"}, {"ryder3", "Ryder (alt)"}, {"bbthin", "B Dup"}, {"janitor", "Janitor"}};
    for (auto& s : story)
    {
        if (img.Has(std::string(s[0]) + ".dff") && img.Has(std::string(s[0]) + ".txd"))
            list.push_back({s[0], std::string(s[1]) + "  (story)", s[0], s[0], true});
    }

    // a few well-known regulars get proper names, the rest show their model name
    static const char* known[][2] = {{"fam1", "Grove Street member 1"}, {"fam2", "Grove Street member 2"},
        {"fam3", "Grove Street member 3"}, {"ballas1", "Ballas member 1"}, {"ballas2", "Ballas member 2"},
        {"ballas3", "Ballas member 3"}, {"lsv1", "Vagos member 1"}, {"lsv2", "Vagos member 2"},
        {"lsv3", "Vagos member 3"}, {"vla1", "Aztecas member 1"}, {"vla2", "Aztecas member 2"},
        {"vla3", "Aztecas member 3"}, {"lapd1", "LSPD officer"}, {"sfpd1", "SFPD officer"}, {"lvpd1", "LVPD officer"},
        {"csher", "Sheriff"}, {"swat", "SWAT"}, {"fbi", "FBI agent"}, {"army", "Army soldier"},
        {"lafd1", "Firefighter (LS)"}, {"medic", "Paramedic"}, {"triada", "Triad member"}, {"dnmylc", "Da Nang Boy"},
        {"male01", "Civilian"}, {"bmybar", "Barber"}, {"wmybell", "Cluckin' Bell worker"}};

    auto peds = gta::ReadPedsIde(pedsIdePath);
    std::vector<Character> regular;
    for (auto& p : peds)
    {
        if (p.id <= 0 || p.id >= 290 || p.model == "null" || !img.Has(p.model + ".dff"))
            continue;
        std::string label;
        for (auto& k : known)
            if (p.model == k[0])
                label = k[1];
        if (label.empty())
        {
            std::string type = p.pedType;
            const char* group = type.find("GANG") != std::string::npos  ? "gang"
                                : type.find("EMG") != std::string::npos ? "emergency"
                                : type.find("GFD") != std::string::npos ? "girlfriend / special"
                                : type.find("SPC") != std::string::npos ? "special"
                                                                         : "civilian";
            std::string upper = p.model;
            for (char& c : upper)
                c = (char)toupper((unsigned char)c);
            label = upper + "  (" + group + ")";
        }
        regular.push_back({p.model, label, p.model, p.txd, false});
    }
    list.insert(list.end(), regular.begin(), regular.end());
    return list;
}
