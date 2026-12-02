#include "PixelSprites.h"

#include <QColor>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace dino {

namespace {

QImage buildSprite(const std::vector<const char*>& rows, const std::unordered_map<char, QColor>& palette) {
    if (rows.empty()) {
        return {};
    }
    int h = static_cast<int>(rows.size());
    int w = static_cast<int>(std::strlen(rows[0]));
    QImage img(w, h, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);

    for (int y = 0; y < h; ++y) {
        const char* row = rows[y];
        for (int x = 0; x < w && row[x] != '\0'; ++x) {
            char c = row[x];
            if (c == '.' || c == ' ') {
                continue;
            }
            auto it = palette.find(c);
            if (it != palette.end()) {
                img.setPixelColor(x, y, it->second);
            }
        }
    }
    return img;
}

} // namespace

const PixelSprites& PixelSprites::instance() {
    static PixelSprites s_inst;
    return s_inst;
}

QImage PixelSprites::toSilhouette(const QImage& src, const QColor& color) {
    QImage out(src.size(), QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    for (int y = 0; y < src.height(); ++y) {
        for (int x = 0; x < src.width(); ++x) {
            if (qAlpha(src.pixel(x, y)) > 20) {
                out.setPixelColor(x, y, color);
            }
        }
    }
    return out;
}

const QImage& PixelSprites::raptorRun(int frame) const {
    return m_raptorRun[frame & 1];
}

const QImage& PixelSprites::raptorDuck(int frame) const {
    return m_raptorDuck[frame & 1];
}

const QImage& PixelSprites::triceratops(int frame) const {
    return m_trike[frame & 1];
}

const QImage& PixelSprites::pterosaur(int frame) const {
    return m_ptero[frame & 1];
}

const QImage& PixelSprites::predatorDino(int frame) const {
    return m_predator[frame & 1];
}

const QImage& PixelSprites::critter(int frame) const {
    return m_critter[frame & 1];
}

PixelSprites::PixelSprites() {
    const std::unordered_map<char, QColor> raptorPal = {
        {'G', QColor(74, 188, 92)},   // bright green scales
        {'D', QColor(42, 126, 62)},   // dark green stripes/shadow
        {'B', QColor(206, 232, 152)}, // belly
        {'E', QColor(255, 240, 90)},  // eye
        {'K', QColor(22, 34, 26)},    // pupil/claw
        {'O', QColor(255, 168, 70)}   // crest/feather accent
    };

    // 20x22 Raptor Run Frame 0
    m_raptorRun[0] = buildSprite({
        "...........OOOO.....",
        "..........OGGGGGGG..",
        ".........OGGGKEGGGG.",
        ".........OGGGGGGGGG.",
        ".........OGGGGGKDK..",
        "........DGGGGGG.....",
        ".......DGGGGGBB.....",
        ".D....DGGGGGBB......",
        "..DD.DGGGGGGBB.KK...",
        "...GGGGGGGGGBB......",
        "....GGGGGGGGG.......",
        ".....GGGGGGG........",
        "......DDDDDG........",
        "......DD..GG........",
        ".....DD....GG.......",
        "....DD......GG......",
        "....KK.......GG.....",
        ".............KK.....",
        "....................",
        "....................",
        "....................",
        "...................."
    }, raptorPal);

    // 20x22 Raptor Run Frame 1
    m_raptorRun[1] = buildSprite({
        "...........OOOO.....",
        "..........OGGGGGGG..",
        ".........OGGGKEGGGG.",
        ".........OGGGGGGGGG.",
        ".........OGGGGGKDK..",
        "........DGGGGGG.....",
        ".......DGGGGGBB.....",
        "DD....DGGGGGBB......",
        "..DD.DGGGGGGBB.KK...",
        "...GGGGGGGGGBB......",
        "....GGGGGGGGG.......",
        ".....GGGGGGG........",
        "......DDDDDG........",
        "......GG..DD........",
        ".......GG..DD.......",
        "......GG....DD......",
        "......KK.....KK.....",
        "....................",
        "....................",
        "....................",
        "....................",
        "...................."
    }, raptorPal);

    // 20x22 Raptor Jump
    m_raptorJump = buildSprite({
        "...........OOOO.....",
        "..........OGGGGGGG..",
        ".........OGGGKEGGGG.",
        ".........OGGGGGGGGG.",
        ".........OGGGGGKDK..",
        "........DGGGGGG.....",
        ".......DGGGGGBB.KK..",
        "DD....DGGGGGBB......",
        "..DD.DGGGGGGBB......",
        "...GGGGGGGGGBB......",
        "....GGGGGGGGG.......",
        ".....GGGGGGG........",
        ".....DD...GG........",
        "....DD.....GG.......",
        "....KK.....KK.......",
        "....................",
        "....................",
        "....................",
        "....................",
        "....................",
        "....................",
        "...................."
    }, raptorPal);

    // 24x14 Raptor Duck Frame 0
    m_raptorDuck[0] = buildSprite({
        ".............OOOO.......",
        "............OGGGGGGG....",
        "...........OGGGKEGGGG...",
        "DDDDD.....DGGGGGGGGGG...",
        "..DDDDDD.DGGGGGGBBKDK...",
        "....GGGGGGGGGGGGBB......",
        "......GGGGGGGGGGBB.KK...",
        ".......DDDDGGGGGG.......",
        ".......DD....GG.........",
        "......DD......GG........",
        "......KK.......KK.......",
        "........................",
        "........................",
        "........................"
    }, raptorPal);

    // 24x14 Raptor Duck Frame 1
    m_raptorDuck[1] = buildSprite({
        ".............OOOO.......",
        "............OGGGGGGG....",
        "...........OGGGKEGGGG...",
        ".DDDD.....DGGGGGGGGGG...",
        "...DDDDD.DGGGGGGBBKDK...",
        "....GGGGGGGGGGGGBB......",
        "......GGGGGGGGGGBB.KK...",
        ".......DDDDGGGGGG.......",
        "........GG..DD..........",
        ".......GG....DD.........",
        ".......KK.....KK........",
        "........................",
        "........................",
        "........................"
    }, raptorPal);

    // Triceratops (28x18) facing left
    const std::unordered_map<char, QColor> trikePal = {
        {'C', QColor(172, 118, 76)},  // body brown
        {'S', QColor(124, 78, 48)},   // dark brown/shadow
        {'F', QColor(198, 146, 98)},  // frill/highlight
        {'H', QColor(244, 236, 212)}, // horns
        {'E', QColor(255, 90, 70)}    // angry eye
    };

    m_trike[0] = buildSprite({
        "......FFFF..................",
        ".....FFFFFF.................",
        "..HH.FFCCCCCCCCC............",
        ".HH..FCCCECCCCCCCCCC........",
        "H....CCCCCCCCCCCCCCCCS......",
        ".HHHCCCCCCCCCCCCCCCCCCSS....",
        "....CCCCCCCCCCCCCCCCCCCSS...",
        ".....SSSSSSSSSSSSSSSSSS..SS.",
        ".....CCCCCC..CCCCCC.........",
        ".....CC..CC..CC..CC.........",
        "....CC....CC.CC...CC........",
        "....HH....HHHH....HH........",
        "............................",
        "............................",
        "............................",
        "............................",
        "............................",
        "............................"
    }, trikePal);

    m_trike[1] = buildSprite({
        "......FFFF..................",
        ".....FFFFFF.................",
        "..HH.FFCCCCCCCCC............",
        ".HH..FCCCECCCCCCCCCC........",
        "H....CCCCCCCCCCCCCCCCS......",
        ".HHHCCCCCCCCCCCCCCCCCCSS....",
        "....CCCCCCCCCCCCCCCCCCCSS...",
        ".....SSSSSSSSSSSSSSSSSS..SS.",
        ".....CCCCCC..CCCCCC.........",
        "......CC..CC..CC..CC........",
        "......CC..CC..CC..CC........",
        "......HH..HH..HH..HH........",
        "............................",
        "............................",
        "............................",
        "............................",
        "............................",
        "............................"
    }, trikePal);

    // Pterosaur (22x14) facing left
    const std::unordered_map<char, QColor> pteroPal = {
        {'P', QColor(176, 98, 152)},
        {'D', QColor(118, 58, 102)},
        {'B', QColor(238, 184, 92)},
        {'E', QColor(255, 240, 120)}
    };

    m_ptero[0] = buildSprite({
        "..........DDDD........",
        "........DDPPPPDD......",
        ".......DPPPPPPPPD.....",
        "..BBBB.PPPPPPPP.......",
        "BBBBBEPPPPPPPPP.......",
        "....PPPPPPPPPPPDDD....",
        "......DDDDDD..........",
        "......................",
        "......................",
        "......................",
        "......................",
        "......................",
        "......................",
        "......................"
    }, pteroPal);

    m_ptero[1] = buildSprite({
        "......................",
        "......................",
        "..BBBB................",
        "BBBBBEPPPPPP..........",
        "....PPPPPPPPPPPDDD....",
        "......DPPPPPPPDD......",
        ".......DPPPPPPD.......",
        "........DPPPPD........",
        ".........DDDD.........",
        "......................",
        "......................",
        "......................",
        "......................",
        "......................"
    }, pteroPal);

    // Boulder (16x14)
    const std::unordered_map<char, QColor> rockPal = {
        {'L', QColor(168, 156, 148)},
        {'M', QColor(118, 108, 102)},
        {'D', QColor(72, 64, 62)}
    };
    m_boulder = buildSprite({
        ".....LLLLLL.....",
        "...LLLLMMMMMM...",
        "..LLLMMMMMMMMD..",
        ".LLMMMMMMMMMMMD.",
        ".LMMMMMMMMMMMMD.",
        "LMMMMDDDDMMMMDDD",
        "MMMMDDDDDDMMMDDD",
        "MMMDDDDDDDDDDDDD",
        "MMDDDDDDDDDDDDDD",
        ".DDDDDDDDDDDDDD.",
        ".DDDDDDDDDDDDDD.",
        "..DDDDDDDDDDDD..",
        "................",
        "................"
    }, rockPal);

    // Meteor (16x16)
    const std::unordered_map<char, QColor> meteorPal = {
        {'Y', QColor(255, 242, 130)},
        {'O', QColor(255, 136, 36)},
        {'R', QColor(214, 48, 32)},
        {'K', QColor(74, 42, 42)}
    };
    m_meteor = buildSprite({
        "..........YYYY..",
        "........YYOOOY..",
        "......YYOOOOOR..",
        ".....YOOOORRRR..",
        "....YOOORKKKRR..",
        "...YOORKKKKKKRO.",
        "..YOORKKKKKKKKO.",
        "..OORKKKKKKKKKR.",
        "..ORKKKKKKKKKKR.",
        "..RKKKKKKKKKKR..",
        "...RKKKKKKKKR...",
        "....RRRRRRRR....",
        "................",
        "................",
        "................",
        "................"
    }, meteorPal);

    // Dino Egg (11x13)
    const std::unordered_map<char, QColor> eggPal = {
        {'W', QColor(238, 248, 224)},
        {'T', QColor(102, 226, 178)},
        {'G', QColor(42, 158, 118)}
    };
    m_egg = buildSprite({
        "....WWW....",
        "...WWWWW...",
        "..WWTTWWW..",
        ".WWTTTWWWW.",
        ".WWWWWWWWG.",
        "WWWWWWTTWWG",
        "WWTTWWTTWWG",
        "WWTTWWWWWWG",
        "WWWWWWWWGGG",
        ".WWWWWWGGG.",
        ".WWGGGGGGG.",
        "..GGGGGGG..",
        "..........."
    }, eggPal);

    // Critter (12x9)
    const std::unordered_map<char, QColor> critPal = {
        {'Y', QColor(255, 212, 68)},
        {'O', QColor(226, 128, 34)},
        {'K', QColor(32, 24, 18)}
    };
    m_critter[0] = buildSprite({
        ".......YYY..",
        "......YYKYK.",
        ".OO..YYYYYY.",
        "OOYYYYYYYY..",
        "..YYYYYYO...",
        "..Y....Y....",
        "..K....K....",
        "............",
        "............"
    }, critPal);

    m_critter[1] = buildSprite({
        ".......YYY..",
        "......YYKYK.",
        "OO...YYYYYY.",
        "..YYYYYYYY..",
        "..YYYYYYO...",
        "...Y..Y.....",
        "...K..K.....",
        "............",
        "............"
    }, critPal);

    // Ground Spike / Stalagmite (16x16)
    const std::unordered_map<char, QColor> spikePal = {
        {'H', QColor(225, 228, 240)},
        {'M', QColor(124, 118, 134)},
        {'D', QColor(64, 58, 72)}
    };
    m_spike = buildSprite({
        ".......H........",
        "......HM........",
        "......HMD.......",
        "...H..HMD.......",
        "..HM..HMMD..H...",
        "..HMD.HMMD.HM...",
        "..HMDHHMMD.HMD..",
        ".HHMDHHMMMDHMD..",
        ".HHMDHHMMMDHMMD.",
        ".HMMMDHMMMDHMMD.",
        "HHMMMDHMMMDHMMMD",
        "HHMMMDHMMMDHMMMD",
        "HMMMMDHMMMDHMMMM",
        "DDDDDDDDDDDDDDDD",
        "DDDDDDDDDDDDDDDD",
        "................"
    }, spikePal);

    // Hanging Stalactite (18x24)
    m_stalactite = buildSprite({
        "DDDDDDDDDDDDDDDDDD",
        "MMMMMMMMMMMMMMMMMM",
        "HHMMMMMDDDDMMMMMDD",
        ".HHMMMD.HHMMDDDDD.",
        ".HHMMMD.HHMMMDDD..",
        ".HMMMD..HHMMMD....",
        "..HMMD..HMMMD.....",
        "..HMMD..HMMMD.....",
        "..HMD....HMMD.....",
        "...HD....HMMD.....",
        "...HD....HMD......",
        ".........HMD......",
        ".........HMD......",
        "..........HD......",
        "..........HD......",
        "..........H.......",
        "..................",
        "..................",
        "..................",
        "..................",
        "..................",
        "..................",
        "..................",
        ".................."
    }, spikePal);

    // Predator Dino (Allosaurus / T-Rex, 26x28, facing left)
    const std::unordered_map<char, QColor> predPal = {
        {'R', QColor(198, 56, 44)},   // crimson scales
        {'D', QColor(124, 28, 28)},   // dark dorsal stripes
        {'B', QColor(238, 178, 128)}, // tan belly
        {'E', QColor(255, 232, 82)},  // fierce yellow eye
        {'W', QColor(246, 244, 232)}, // teeth/claws
        {'S', QColor(255, 138, 42)}   // dorsal spikes
    };
    m_predator[0] = buildSprite({
        "....SSSS..................",
        "..RRRRRRRR................",
        ".RRERRRRRRR...............",
        "RRRRRRRRRRR...............",
        "WWWWWRRRRRR...............",
        ".....RRRRRRR..............",
        ".WWWRRRRRRRRR.............",
        "....RRRRRRRRRRS...........",
        ".....BBBRRRRRRRRS.........",
        ".....BBBRRRRRRRRRRS.......",
        ".....BBBBRRRRRRRRRRRR.....",
        "....WW..BBRRRRRRRRRRRRR...",
        ".......BBBRRRRRRRRRRRRRRR.",
        "........RRRRRRRRRRRRRRR...",
        "........RRRRRRRRRRR.......",
        "........DDDRRRDD..........",
        "........DDDRRRDD..........",
        "........DDD..RRR..........",
        ".......DDD....RRR.........",
        ".......DDD....RRR.........",
        "......DDD......RRR........",
        "......WW........RRR.......",
        "................WW........",
        "..........................",
        "..........................",
        "..........................",
        "..........................",
        ".........................."
    }, predPal);

    m_predator[1] = buildSprite({
        "....SSSS..................",
        "..RRRRRRRR................",
        ".RRERRRRRRR...............",
        "RRRRRRRRRRR...............",
        "WWWWWRRRRRR...............",
        ".....RRRRRRR..............",
        ".WWWRRRRRRRRR.............",
        "....RRRRRRRRRRS...........",
        ".....BBBRRRRRRRRS.........",
        ".....BBBRRRRRRRRRRS.......",
        ".....BBBBRRRRRRRRRRRR.....",
        "....WW..BBRRRRRRRRRRRRR...",
        ".......BBBRRRRRRRRRRRRRRR.",
        "........RRRRRRRRRRRRRRR...",
        "........RRRRRRRRRRR.......",
        "........RRRRRDDD..........",
        "........RRRRRDDD..........",
        "........RRR..DDD..........",
        ".........RRR..DDD.........",
        ".........RRR...DDD........",
        "........RRR....DDD........",
        "........WW......WW........",
        "..........................",
        "..........................",
        "..........................",
        "..........................",
        "..........................",
        ".........................."
    }, predPal);
}

} // namespace dino
