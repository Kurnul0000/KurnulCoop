// Loads every character the launcher lists, straight from a game folder, the same way the
// launcher's preview does. Exit code 0 = all of them parsed.
//   model-test "/path/to/GTA San Andreas"
#include "../../launcher/src/characters.h"
#include <cstdio>

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        printf("usage: %s <game folder>\n", argv[0]);
        return 2;
    }
    std::string dir = argv[1];
    gta::ImgArchive gta3, player;
    if (!gta3.Open(dir + "/models/gta3.img"))
    {
        printf("can't open models/gta3.img\n");
        return 1;
    }
    bool hasPlayer = player.Open(dir + "/models/player.img");

    auto list = BuildCharacterList(gta3, dir + "/data/peds.ide");
    int ok = 0, fail = 0;
    for (auto& c : list)
    {
        gta::Model model;
        std::map<std::string, gta::Image> textures;
        if (!LoadCharacterModel(gta3, hasPlayer ? &player : nullptr, c, model, textures) || textures.empty())
        {
            printf("FAIL %s\n", c.skin.c_str());
            fail++;
            continue;
        }
        float height = model.maxY - model.minY;
        if (height < 1.0f || height > 3.0f)
            printf("odd height %.2f for %s\n", height, c.skin.c_str());
        ok++;
    }
    printf("%zu characters: %d ok, %d failed\n", list.size(), ok, fail);
    return fail ? 1 : 0;
}
