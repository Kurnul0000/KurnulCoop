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

    // Story characters only. "special" ones are loaded through a special character slot in game,
    // the girlfriends are ordinary peds.ide models.
    struct Story
    {
        const char* model;
        const char* name;
        bool special;
    };
    static const Story story[] = {{"sweet", "Sweet", true}, {"smoke", "Big Smoke", true}, {"ryder", "Ryder", true},
        {"cesar", "Cesar Vialpando", true}, {"kendl", "Kendl", true}, {"cat", "Catalina", true},
        {"ogloc", "OG Loc", true}, {"tenpen", "Officer Tenpenny", true}, {"pulaski", "Officer Pulaski", true},
        {"hern", "Officer Hernandez", true}, {"wuzimu", "Woozie", true}, {"truth", "The Truth", true},
        {"torino", "Mike Toreno", true}, {"tbone", "T-Bone Mendez", true}, {"zero", "Zero", true},
        {"maddogg", "Madd Dogg", true}, {"jizzy", "Jizzy B", true}, {"bbthin", "Big Bear", true},
        {"emmet", "Emmet", true}, {"rose", "Rosie", true}, {"maccer", "Maccer", true}, {"paul", "Paul", true},
        {"jethro", "Jethro", true}, {"dwayne", "Dwayne", true}, {"suzie", "Su Xi Mu", true},
        {"sindaco", "Johnny Sindacco", true}, {"forelli", "Forelli", true}, {"claude", "Claude", true},
        {"andre", "Andre", true}, {"smokev", "Big Smoke (vest)", true}, {"ryder2", "Ryder (disguise)", true},
        {"gangrl3", "Denise", false}, {"mecgrl3", "Michelle", false}, {"nurgrl3", "Katie", false},
        {"crogrl3", "Helena", false}, {"copgrl3", "Barbara", false}, {"gungrl3", "Millie", false}};

    for (auto& s : story)
    {
        if (img.Has(std::string(s.model) + ".dff") && img.Has(std::string(s.model) + ".txd"))
            list.push_back({s.model, s.name, s.model, s.model, s.special});
    }
    // Everyone else from peds.ide: gangs, cops, civilians. In game they keep their own voice and walk.
    static const char* known[][2] = {{"fam1", "Grove Street member 1"}, {"fam2", "Grove Street member 2"},
        {"fam3", "Grove Street member 3"}, {"ballas1", "Ballas member 1"}, {"ballas2", "Ballas member 2"},
        {"ballas3", "Ballas member 3"}, {"lsv1", "Vagos member 1"}, {"lsv2", "Vagos member 2"},
        {"lsv3", "Vagos member 3"}, {"vla1", "Aztecas member 1"}, {"vla2", "Aztecas member 2"},
        {"vla3", "Aztecas member 3"}, {"triada", "Triad member"}, {"dnmylc", "Da Nang Boy"},
        {"lapd1", "LSPD officer"}, {"sfpd1", "SFPD officer"}, {"lvpd1", "LVPD officer"}, {"csher", "Sheriff"},
        {"swat", "SWAT"}, {"fbi", "FBI agent"}, {"army", "Army soldier"}, {"lafd1", "Firefighter"},
        {"lvemt1", "Paramedic"}, {"male01", "Civilian"}};

    std::vector<Character> others;
    for (auto& p : gta::ReadPedsIde(pedsIdePath))
    {
        if (p.id <= 0 || p.id >= 290 || p.model == "null" || !img.Has(p.model + ".dff"))
            continue;
        bool already = false;
        for (auto& c : list)
            already = already || c.skin == p.model;
        if (already)
            continue;

        std::string label;
        for (auto& k : known)
            if (p.model == k[0])
                label = k[1];
        if (label.empty())
        {
            const std::string& t = p.pedType;
            const char* group = t.find("GANG") != std::string::npos  ? "gang"
                                : t.find("EMG") != std::string::npos ? "emergency"
                                : t.find("GFD") != std::string::npos ? "special"
                                : t.find("SPC") != std::string::npos ? "special"
                                                                     : "civilian";
            std::string upper = p.model;
            for (char& ch : upper)
                ch = (char)toupper((unsigned char)ch);
            label = upper + "  (" + group + ")";
        }
        others.push_back({p.model, "  " + label, p.model, p.txd, false});
    }
    list.insert(list.end(), others.begin(), others.end());
    return list;
}
