// Parses every character the launcher can show, straight from the game folder.
//   model-test <game folder> [model to dump as .ppm texture atlas check]
#include "../../launcher/src/gtamodel.h"
#include <cstdio>

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        printf("usage: %s <game folder>\n", argv[0]);
        return 2;
    }
    std::string dir = argv[1];
    gta::ImgArchive img;
    if (!img.Open(dir + "/models/gta3.img"))
    {
        printf("can't open gta3.img\n");
        return 1;
    }
    auto peds = gta::ReadPedsIde(dir + "/data/peds.ide");
    const char* specials[] = {"sweet", "ryder", "smoke", "cesar", "ogloc", "tenpen", "pulaski", "hern", "kendl",
        "catalina", "wuzimu", "truth", "toreno", "maccer", "rose", "paul", "jethro", "dwayne", "zero", "woozie"};
    for (auto s : specials)
        peds.push_back({-1, s, s, "SPECIAL"});

    int ok = 0, fail = 0, missingTex = 0;
    for (auto& p : peds)
    {
        if (p.model == "null" || p.id >= 290)
            continue;
        std::vector<uint8_t> dff, txd;
        gta::Model model;
        std::map<std::string, gta::Image> textures;
        bool good = img.Read(p.model + ".dff", dff) && gta::ReadDff(dff, model) && img.Read(p.txd + ".txd", txd) &&
                    gta::ReadTxd(txd, textures);
        if (!good)
        {
            printf("FAIL %4d %s\n", p.id, p.model.c_str());
            fail++;
            continue;
        }
        size_t tris = 0;
        for (auto& m : model.meshes)
        {
            tris += m.triangles.size();
            for (auto& t : m.materialTextures)
                if (!t.empty() && !textures.count(t))
                    missingTex++;
        }
        if (p.id < 0 || p.id % 40 == 0)
            printf("ok   %4d %-10s meshes %zu tris %5zu textures %zu height %.2f\n", p.id, p.model.c_str(),
                model.meshes.size(), tris, textures.size(), model.maxZ - model.minZ);
        ok++;
    }
    printf("\n%d parsed, %d failed, %d material textures not found in their txd\n", ok, fail, missingTex);
    return fail ? 1 : 0;
}
