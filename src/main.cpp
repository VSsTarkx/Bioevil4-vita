#include <vitasdk.h>
#include <vitaGL.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_mixer.h>
#include <cmath>
#include <vector>
#include <string>
#include <algorithm>
#include <dirent.h>
#include "level1_data.h"

const int VITA_W = 960;
const int VITA_H = 544;
const int GAME_H = 240;
const int LEVEL_W = 4848;

struct Texture {
    GLuint id = 0;
    int w = 0, h = 0;
};

struct RectBox {
    float x, y, w, h;
    bool jumpthru;
};

struct Prop {
    Texture* tex;
    float x, y, w, h;
    float ox, oy;
    bool flipX;
};

struct Player {
    float x = 144.0f;
    float y = 184.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    bool onGround = false;
    bool facingRight = true;
    int hp = 3;
    int maxHp = 3;
    int gunHeld = 1;
    int gold = 0;
    float invTimer = 0.0f;
    float animTimer = 0.0f;
    float shotAnimTimer = 0.0f;
};

struct Enemy {
    int type; // 0 = Manuel, 1 = Diego, 2 = Maria, 3 = Chainsaw Boss
    float x, y;
    float vx, vy;
    int hp, maxHp;
    bool facingRight;
    bool onGround;
    bool active;
    float aiTimer;
    float animTimer;
};

struct BearTrap {
    float x, y;
    bool closed;
    float animTimer;
};

struct BreakableBox {
    float x, y;
    bool active;
};

struct Bullet {
    float x, y;
    float vx, vy;
    bool fromEnemy;
    bool active;
};

struct Pickup {
    int type; // 0 = Herb, 1 = Coin
    float x, y, vy;
    bool active;
};

typedef std::vector<Enemy> EnemyList;
typedef std::vector<Bullet> BulletList;
typedef std::vector<Pickup> PickupList;
typedef std::vector<BearTrap> TrapList;
typedef std::vector<BreakableBox> BoxList;

Texture loadTexture(const char* path) {
    Texture tex;
    SDL_Surface* surf = IMG_Load(path);
    if (!surf) return tex;

    SDL_Surface* rgba = SDL_ConvertSurfaceFormat(surf, SDL_PIXELFORMAT_ABGR8888, 0);
    SDL_FreeSurface(surf);

    tex.w = rgba->w;
    tex.h = rgba->h;

    glGenTextures(1, &tex.id);
    glBindTexture(GL_TEXTURE_2D, tex.id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, tex.w, tex.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba->pixels);

    SDL_FreeSurface(rgba);
    return tex;
}

Texture loadTextureSmart(const std::string& baseName) {
    std::vector<std::string> paths = {
        "app0:assets/" + baseName + "-sheet0.png",
        "app0:assets/" + baseName + ".png",
        "app0:assets/" + baseName + "-sheet1.png"
    };

    for (const auto& p : paths) {
        Texture tex = loadTexture(p.c_str());
        if (tex.id != 0) return tex;
    }

    DIR* dir = opendir("app0:assets");
    if (dir) {
        struct dirent* ent;
        while ((ent = readdir(dir)) != nullptr) {
            std::string fname = ent->d_name;
            if (fname.find(baseName) != std::string::npos && fname.find(".png") != std::string::npos) {
                std::string full = "app0:assets/" + fname;
                Texture tex = loadTexture(full.c_str());
                if (tex.id != 0) {
                    closedir(dir);
                    return tex;
                }
            }
        }
        closedir(dir);
    }
    return Texture();
}

void drawSprite(const Texture& tex, int srcX, int srcY, int srcW, int srcH,
                float dstX, float dstY, float dstW, float dstH,
                float originX, float originY, bool flipX) {
    if (tex.id == 0) return;

    float u1 = (float)srcX / tex.w;
    float v1 = (float)srcY / tex.h;
    float u2 = (float)(srcX + srcW) / tex.w;
    float v2 = (float)(srcY + srcH) / tex.h;
    if (flipX) std::swap(u1, u2);

    float x1 = dstX - (dstW * originX);
    float y1 = dstY - (dstH * originY);
    float x2 = x1 + dstW;
    float y2 = y1 + dstH;

    glBindTexture(GL_TEXTURE_2D, tex.id);
    glBegin(GL_QUADS);
        glTexCoord2f(u1, v1); glVertex2f(x1, y1);
        glTexCoord2f(u2, v1); glVertex2f(x2, y1);
        glTexCoord2f(u2, v2); glVertex2f(x2, y2);
        glTexCoord2f(u1, v2); glVertex2f(x1, y2);
    glEnd();
}

void drawTileLayer(const Texture& tileset, const std::vector<int>& grid,
                   int offsetX, int offsetY, int cols, int rows,
                   float camX, float parallax, float screenW) {
    if (tileset.id == 0 || tileset.w <= 0) return;
    int tilesPerRow = tileset.w / 16;
    if (tilesPerRow <= 0) return;

    float scrollX = camX * parallax;
    int cStart = std::max(0, (int)((scrollX - offsetX) / 16) - 1);
    int cEnd   = std::min(cols - 1, (int)((scrollX + screenW - offsetX) / 16) + 2);

    glBindTexture(GL_TEXTURE_2D, tileset.id);
    glBegin(GL_QUADS);
    for (int r = 0; r < rows; ++r) {
        float y1 = (float)(offsetY + r * 16);
        float y2 = y1 + 16.0f;
        for (int c = cStart; c <= cEnd; ++c) {
            int tid = grid[r * cols + c];
            if (tid < 0) continue;
            int sx = (tid % tilesPerRow) * 16;
            int sy = (tid / tilesPerRow) * 16;
            float u1 = (float)sx / tileset.w;
            float v1 = (float)sy / tileset.h;
            float u2 = (float)(sx + 16) / tileset.w;
            float v2 = (float)(sy + 16) / tileset.h;
            float x1 = (float)(offsetX + c * 16) - scrollX;
            float x2 = x1 + 16.0f;
            glTexCoord2f(u1, v1); glVertex2f(x1, y1);
            glTexCoord2f(u2, v1); glVertex2f(x2, y1);
            glTexCoord2f(u2, v2); glVertex2f(x2, y2);
            glTexCoord2f(u1, v2); glVertex2f(x1, y2);
        }
    }
    glEnd();
}

void drawTiledX(const Texture& tex, float camX, float parallax, float y, float h, float screenW) {
    if (tex.id == 0 || tex.w <= 0) return;
    float startX = -std::fmod(camX * parallax, (float)tex.w);
    if (startX > 0) startX -= tex.w;
    for (float x = startX; x < screenW + tex.w; x += tex.w) {
        drawSprite(tex, 0, 0, tex.w, tex.h, x, y, (float)tex.w, h, 0.0f, 0.0f, false);
    }
}

void drawRectColor(float x, float y, float w, float h, float r, float g, float b, float a) {
    glDisable(GL_TEXTURE_2D);
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
        glVertex2f(x, y);
        glVertex2f(x + w, y);
        glVertex2f(x + w, y + h);
        glVertex2f(x, y + h);
    glEnd();
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glEnable(GL_TEXTURE_2D);
}

bool checkAABB(float ax, float ay, float aw, float ah, float bx, float by, float bw, float bh) {
    return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by;
}

void setupProjection(bool widescreen, int& outGameW) {
    if (widescreen) {
        outGameW = 424;
        glViewport(0, 0, VITA_W, VITA_H);
    } else {
        outGameW = 256;
        int viewW = (int)(256 * ((float)VITA_H / GAME_H));
        glViewport((VITA_W - viewW) / 2, 0, viewW, VITA_H);
    }
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, outGameW, GAME_H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

void resetLevelState(Player& player, EnemyList& enemies, BulletList& bullets, PickupList& pickups,
                     TrapList& traps, BoxList& boxes, bool& bossSpawned, float& camX, Mix_Music* bgmLevel) {
    player = Player();
    bullets.clear();
    pickups.clear();
    bossSpawned = false;
    camX = 0.0f;

    traps = {
        {304, 192, false, 0}, {336, 192, false, 0}, {752, 192, false, 0},
        {880, 176, false, 0}, {1136, 192, false, 0}, {2064, 192, false, 0},
        {2128, 192, false, 0}, {2272, 160, false, 0}, {2816, 176, false, 0},
        {2880, 192, false, 0}, {3424, 80, false, 0}, {3712, 112, false, 0}
    };

    boxes = {
        {352, 96, true}, {400, 96, true}, {1080, 59, true},
        {1456, 160, true}, {2896, 64, true}
    };

    enemies.clear();
    enemies.push_back({2, 240,  192, 0, 0, 2, 2, false, true, true, 0, 0});
    enemies.push_back({2, 270,  192, 0, 0, 2, 2, false, true, true, 0, 0});
    enemies.push_back({0, 440,  192, 0, 0, 3, 3, false, true, true, 0, 0});
    enemies.push_back({0, 600,  176, 0, 0, 3, 3, false, true, true, 0, 0});
    enemies.push_back({2, 820,  160, 0, 0, 2, 2, false, true, true, 0, 0});
    enemies.push_back({0, 1152, 192, 0, 0, 3, 3, false, true, true, 0, 0});
    enemies.push_back({1, 1216, 144, 0, 0, 6, 6, false, true, true, 0, 0});
    enemies.push_back({1, 1504, 112, 0, 0, 6, 6, false, true, true, 0, 0});
    enemies.push_back({0, 1952, 192, 0, 0, 3, 3, false, true, true, 0, 0});
    enemies.push_back({2, 2100, 192, 0, 0, 2, 2, false, true, true, 0, 0});
    enemies.push_back({0, 2432, 160, 0, 0, 3, 3, false, true, true, 0, 0});
    enemies.push_back({0, 2704, 160, 0, 0, 3, 3, false, true, true, 0, 0});
    enemies.push_back({1, 2960, 128, 0, 0, 6, 6, false, true, true, 0, 0});
    enemies.push_back({1, 3152, 144, 0, 0, 6, 6, false, true, true, 0, 0});
    enemies.push_back({0, 3744, 112, 0, 0, 3, 3, false, true, true, 0, 0});
    enemies.push_back({1, 3936, 128, 0, 0, 6, 6, false, true, true, 0, 0});
    enemies.push_back({0, 4144, 128, 0, 0, 3, 3, false, true, true, 0, 0});

    if (bgmLevel) Mix_PlayMusic(bgmLevel, -1);
}
int main(int argc, char* argv[]) {
    vglInit(0x800000);
    SDL_Init(SDL_INIT_AUDIO);
    IMG_Init(IMG_INIT_PNG);
    Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048);
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);

    bool widescreen = true;
    int gameW = 424;
    setupProjection(widescreen, gameW);

    glEnable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    Texture texSky       = loadTextureSmart("tiledbackground");
    Texture texForest    = loadTextureSmart("forest");
    Texture texForest2   = loadTextureSmart("forest2");
    Texture texPlayer0   = loadTextureSmart("player");
    Texture texPlayer1   = loadTexture("app0:assets/player-sheet1.png");
    Texture texArmPistol = loadTextureSmart("armpistol");
    Texture texArmShot   = loadTextureSmart("armshotgun");
    Texture texBullet    = loadTextureSmart("bulletpistol");
    Texture texBulletShot= loadTextureSmart("bulletshotgun");
    Texture texAxe       = loadTextureSmart("diegoweapon");
    Texture texManuel    = loadTextureSmart("manuel");
    Texture texDiego     = loadTextureSmart("diego");
    Texture texMaria     = loadTextureSmart("maria");
    Texture texChainsaw  = loadTextureSmart("chainsaw");
    Texture texBearTrap  = loadTextureSmart("beartrap");
    Texture texSmashBox  = loadTextureSmart("smashbox");
    Texture texCar       = loadTextureSmart("car");
    Texture texHut       = loadTextureSmart("hut");
    Texture texHouse     = loadTextureSmart("house");
    Texture texSign1     = loadTextureSmart("sign1");
    Texture texSign2     = loadTextureSmart("sign2");
    Texture texBridge    = loadTextureSmart("bridgefalling");
    Texture texBridgeSt  = loadTextureSmart("bridgestart");
    Texture texHerb      = loadTextureSmart("herb");
    Texture texCoin      = loadTextureSmart("coinbox");
    Texture texHearts    = loadTextureSmart("heartx3");
    Texture texHudBack   = loadTextureSmart("hudgunback");
    Texture texHudPistol = loadTextureSmart("hudpistol");
    Texture texHudShot   = loadTexture("app0:assets/hudpistol-sheet1.png");
    Texture texHudCoinBk = loadTextureSmart("hudcoinback");
    Texture texHudCoin   = loadTextureSmart("hudcoin");
    Texture texHudAmmo   = loadTextureSmart("hudammo");
    Texture texBossHud   = loadTextureSmart("bosshealth");
    Texture texPause     = loadTextureSmart("pause");

    std::vector<int> gridTrees   = decodeRLE(MAP_TREES.rle,    MAP_TREES.cols * MAP_TREES.rows);
    std::vector<int> gridBushesA = decodeRLE(MAP_BUSHES_A.rle, MAP_BUSHES_A.cols * MAP_BUSHES_A.rows);
    std::vector<int> gridBushesB = decodeRLE(MAP_BUSHES_B.rle, MAP_BUSHES_B.cols * MAP_BUSHES_B.rows);
    std::vector<int> gridTilesA  = decodeRLE(MAP_TILES_A.rle,  MAP_TILES_A.cols * MAP_TILES_A.rows);
    std::vector<int> gridTilesB  = decodeRLE(MAP_TILES_B.rle,  MAP_TILES_B.cols * MAP_TILES_B.rows);

    Mix_Chunk* sfxShoot   = Mix_LoadWAV("app0:assets/shoot.ogg");
    Mix_Chunk* sfxShotgun = Mix_LoadWAV("app0:assets/shotgun.ogg");
    Mix_Chunk* sfxJump    = Mix_LoadWAV("app0:assets/jump003.ogg");
    Mix_Chunk* sfxHit     = Mix_LoadWAV("app0:assets/shoot004.ogg");
    Mix_Chunk* sfxDie     = Mix_LoadWAV("app0:assets/meatyshorter.ogg");
    Mix_Chunk* sfxCollect = Mix_LoadWAV("app0:assets/collect.ogg");
    Mix_Chunk* sfxCoin    = Mix_LoadWAV("app0:assets/pickup_coin3.ogg");
    Mix_Chunk* sfxSnap    = Mix_LoadWAV("app0:assets/snap.ogg");
    Mix_Chunk* sfxBox     = Mix_LoadWAV("app0:assets/bullethit004.ogg");
    Mix_Music* bgmLevel   = Mix_LoadMUS("app0:assets/Level_II-003.ogg");
    Mix_Music* bgmBoss    = Mix_LoadMUS("app0:assets/bossfight-004.ogg");

    std::vector<RectBox> solids = {
        {0, 192, 480, 48, false},
        {512, 176, 128, 64, false},
        {688, 192, 80, 48, false},
        {768, 160, 64, 80, false},
        {864, 176, 32, 64, false},
        {928, 192, 48, 48, false},
        {1008, 176, 80, 64, false},
        {1120, 192, 144, 48, false},
        {1264, 144, 112, 96, false},
        {1632, 128, 192, 112, false},
        {1824, 192, 368, 48, false},
        {2192, 176, 32, 64, false},
        {2256, 160, 96, 80, false},
        {2352, 160, 320, 16, true},
        {2672, 160, 96, 80, false},
        {2800, 176, 32, 64, false},
        {2864, 192, 32, 48, false},
        {2928, 208, 96, 32, false},
        {3120, 144, 128, 96, false},
        {3488, 144, 32, 96, false},
        {3552, 128, 32, 112, false},
        {3616, 112, 192, 128, false},
        {3920, 128, 48, 112, false},
        {4000, 128, 32, 112, false},
        {4064, 128, 32, 112, false},
        {4128, 128, 32, 112, false},
        {4208, 192, 48, 48, false},
        {4288, 176, 96, 64, false},
        {4416, 160, 432, 80, false},
        {304, 96, 144, 16, true},
        {304, 144, 48, 16, true},
        {1136, 96, 112, 16, true},
        {1200, 144, 48, 16, true},
        {1424, 112, 96, 16, true},
        {1424, 160, 48, 16, true},
        {1552, 64, 48, 16, true},
        {2928, 128, 96, 16, true},
        {3056, 160, 48, 16, true},
        {3296, 128, 64, 16, true},
        {3392, 80, 64, 16, true},
        {3840, 128, 48, 16, true}
    };

    std::vector<Prop> props = {
        {&texCar,      48,   192, 96, 48, 0.5f, 1.0f, false},
        {&texSign1,    176,  192, 32, 48, 0.0f, 1.0f, false},
        {&texSign2,    304,  96,  48, 48, 0.0f, 1.0f, false},
        {&texSign2,    400,  96,  48, 48, 0.0f, 1.0f, false},
        {&texSign1,    560,  176, 32, 48, 0.0f, 1.0f, false},
        {&texSign2,    768,  160, 48, 48, 0.0f, 1.0f, false},
        {&texSign1,    1184, 96,  32, 48, 0.0f, 1.0f, false},
        {&texSign1,    1568, 64,  32, 48, 0.0f, 1.0f, false},
        {&texHut,      1664, 48,  144,80, 0.0f, 0.0f, false},
        {&texSign2,    1824, 192, 48, 48, 0.0f, 1.0f, false},
        {&texSign1,    2032, 192, 32, 48, 0.0f, 1.0f, false},
        {&texBridgeSt, 2336, 96,  16, 64, 0.0f, 0.0f, false},
        {&texBridgeSt, 2688, 96,  16, 64, 0.0f, 0.0f, true},
        {&texSign1,    2704, 160, 32, 48, 0.0f, 1.0f, false},
        {&texSign2,    2928, 64,  48, 48, 0.0f, 1.0f, false},
        {&texSign2,    3840, 128, 48, 48, 0.0f, 1.0f, false},
        {&texSign1,    4224, 192, 32, 48, 0.0f, 1.0f, false},
        {&texHouse,    4432, 16,  208,144,0.0f, 0.0f, false},
        {&texSign2,    4640, 160, 48, 48, 0.0f, 1.0f, false}
    };

    Player player;
    EnemyList enemies;
    BulletList bullets;
    PickupList pickups;
    TrapList traps;
    BoxList boxes;
    bool bossSpawned = false;
    bool paused = false;
    float camX = 0.0f;

    resetLevelState(player, enemies, bullets, pickups, traps, boxes, bossSpawned, camX, bgmLevel);

    const int pIdle[4][2] = {{1, 1}, {43, 1}, {85, 1}, {1, 43}};
    const int pWalk[5][2] = {{43, 43}, {85, 43}, {1, 85}, {43, 85}, {85, 85}};
    const int mWalk[6][2] = {{1, 1}, {43, 1}, {85, 1}, {1, 43}, {43, 43}, {85, 43}};
    const int dIdle[4][2] = {{1, 1}, {51, 1}, {1, 51}, {51, 51}};
    const int rWalk[4][2] = {{1, 1}, {43, 1}, {85, 1}, {1, 43}};
    const int cWalk[5][2] = {{83, 83}, {165, 83}, {1, 165}, {83, 165}, {165, 165}};

    SceCtrlData pad, oldPad;
    memset(&oldPad, 0, sizeof(oldPad));
    const float dt = 1.0f / 60.0f;

    while (1) {
        sceCtrlPeekBufferPositive(0, &pad, 1);
        uint32_t pressed = pad.buttons & ~oldPad.buttons;

        if ((pad.buttons & SCE_CTRL_START) && (pad.buttons & SCE_CTRL_SELECT)) break;

        if (pressed & SCE_CTRL_START) {
            paused = !paused;
        }

        if (paused) {
            if (pressed & SCE_CTRL_CROSS) paused = false;
            if (pressed & SCE_CTRL_TRIANGLE) {
                widescreen = !widescreen;
                setupProjection(widescreen, gameW);
            }
            if (pressed & SCE_CTRL_CIRCLE) {
                resetLevelState(player, enemies, bullets, pickups, traps, boxes, bossSpawned, camX, bgmLevel);
                paused = false;
            }
        } else {
            if ((pressed & SCE_CTRL_LTRIGGER) || (pressed & SCE_CTRL_TRIANGLE)) {
                player.gunHeld = (player.gunHeld == 1) ? 2 : 1;
            }

            player.vx = 0.0f;
            if ((pad.buttons & SCE_CTRL_LEFT) || pad.lx < 80) {
                player.vx = -95.0f;
                player.facingRight = false;
            }
            if ((pad.buttons & SCE_CTRL_RIGHT) || pad.lx > 175) {
                player.vx = 95.0f;
                player.facingRight = true;
            }

            if ((pressed & SCE_CTRL_CROSS) && player.onGround) {
                player.vy = -255.0f;
                player.onGround = false;
                if (sfxJump) Mix_PlayChannel(-1, sfxJump, 0);
            }

            if ((pressed & SCE_CTRL_SQUARE) || (pressed & SCE_CTRL_RTRIGGER)) {
                player.shotAnimTimer = 0.15f;
                float bx = player.x + (player.facingRight ? 14.0f : -14.0f);
                float by = player.y - 18.0f;
                float dir = player.facingRight ? 1.0f : -1.0f;

                if (player.gunHeld == 1) {
                    if (sfxShoot) Mix_PlayChannel(-1, sfxShoot, 0);
                    bullets.push_back({bx, by, 310.0f * dir, 0.0f, false, true});
                } else {
                    if (sfxShotgun) Mix_PlayChannel(-1, sfxShotgun, 0);
                    bullets.push_back({bx, by, 310.0f * dir, -35.0f, false, true});
                    bullets.push_back({bx, by, 320.0f * dir,   0.0f, false, true});
                    bullets.push_back({bx, by, 310.0f * dir,  35.0f, false, true});
                }
            }
            float prevY = player.y;
            player.vy += 650.0f * dt;
            player.x += player.vx * dt;
            player.y += player.vy * dt;

            if (player.x < 16.0f) player.x = 16.0f;
            if (player.x > LEVEL_W - 16.0f) player.x = LEVEL_W - 16.0f;

            player.onGround = false;
            for (const auto& s : solids) {
                if (player.x + 6 > s.x && player.x - 6 < s.x + s.w) {
                    if (player.vy >= 0 && prevY <= s.y + 4 && player.y >= s.y) {
                        player.y = s.y;
                        player.vy = 0;
                        player.onGround = true;
                    } else if (!s.jumpthru && player.y > s.y + 6 && player.y - 24 < s.y + s.h) {
                        if (player.vx > 0 && player.x - 6 < s.x) player.x = s.x - 6;
                        if (player.vx < 0 && player.x + 6 > s.x + s.w) player.x = s.x + s.w + 6;
                    }
                }
            }

            for (auto& t : traps) {
                if (!t.closed && player.invTimer <= 0.0f &&
                    checkAABB(player.x - 5, player.y - 12, 10, 12, t.x - 7, t.y - 6, 14, 6)) {
                    t.closed = true;
                    player.hp--;
                    player.invTimer = 1.2f;
                    if (sfxSnap) Mix_PlayChannel(-1, sfxSnap, 0);
                    if (player.hp <= 0) resetLevelState(player, enemies, bullets, pickups, traps, boxes, bossSpawned, camX, bgmLevel);
                }
            }

            if (player.y > GAME_H + 30) {
                resetLevelState(player, enemies, bullets, pickups, traps, boxes, bossSpawned, camX, bgmLevel);
            }

            if (!bossSpawned && player.x > 4320.0f) {
                bossSpawned = true;
                enemies.push_back({3, 4720.0f, 160.0f, 0, 0, 25, 25, false, true, true, 0, 0});
                if (bgmBoss) Mix_PlayMusic(bgmBoss, -1);
            }

            float targetCam = player.x - (gameW * 0.4f);
            if (targetCam < 0.0f) targetCam = 0.0f;
            if (targetCam > LEVEL_W - gameW) targetCam = LEVEL_W - gameW;
            camX += (targetCam - camX) * 0.15f;

            for (auto& e : enemies) {
                if (!e.active) continue;
                float dist = player.x - e.x;
                if (std::abs(dist) > 360.0f && e.type != 3) continue;

                e.animTimer += dt * 8.0f;
                e.aiTimer += dt;

                if (e.type == 0) {
                    e.facingRight = (dist > 0);
                    e.vx = e.facingRight ? 65.0f : -65.0f;
                } else if (e.type == 1) {
                    e.facingRight = (dist > 0);
                    e.vx = 0.0f;
                    if (e.aiTimer > 2.2f) {
                        e.aiTimer = 0.0f;
                        bullets.push_back({e.x, e.y - 22.0f, e.facingRight ? 150.0f : -150.0f, -40.0f, true, true});
                    }
                } else if (e.type == 2) {
                    e.facingRight = (dist > 0);
                    e.vx = e.facingRight ? 55.0f : -55.0f;
                } else if (e.type == 3) {
                    e.facingRight = (dist > 0);
                    e.vx = e.facingRight ? 88.0f : -88.0f;
                }

                float ePrevY = e.y;
                e.vy += 650.0f * dt;
                e.x += e.vx * dt;
                e.y += e.vy * dt;

                for (const auto& s : solids) {
                    if (e.x + 8 > s.x && e.x - 8 < s.x + s.w) {
                        if (e.vy >= 0 && ePrevY <= s.y + 4 && e.y >= s.y) {
                            e.y = s.y;
                            e.vy = 0;
                            e.onGround = true;
                        }
                    }
                }

                float ew = (e.type == 3) ? 24.0f : 14.0f;
                float eh = (e.type == 3) ? 36.0f : 24.0f;
                if (player.invTimer <= 0.0f && checkAABB(player.x - 6, player.y - 24, 12, 24, e.x - ew / 2, e.y - eh, ew, eh)) {
                    player.hp--;
                    player.invTimer = 1.2f;
                    if (sfxHit) Mix_PlayChannel(-1, sfxHit, 0);
                    if (player.hp <= 0) resetLevelState(player, enemies, bullets, pickups, traps, boxes, bossSpawned, camX, bgmLevel);
                }
            }

            for (auto& b : bullets) {
                if (!b.active) continue;
                b.x += b.vx * dt;
                b.y += b.vy * dt;
                if (b.fromEnemy) b.vy += 120.0f * dt;

                if (b.x < camX - 40 || b.x > camX + gameW + 40 || b.y > GAME_H) {
                    b.active = false;
                    continue;
                }

                if (!b.fromEnemy) {
                    for (auto& bx : boxes) {
                        if (!bx.active) continue;
                        if (checkAABB(b.x - 4, b.y - 4, 8, 8, bx.x - 10, bx.y - 16, 20, 16)) {
                            b.active = false;
                            bx.active = false;
                            if (sfxBox) Mix_PlayChannel(-1, sfxBox, 0);
                            pickups.push_back({1, bx.x, bx.y - 8.0f, -120.0f, true});
                            break;
                        }
                    }
                    if (!b.active) continue;

                    for (auto& e : enemies) {
                        if (!e.active) continue;
                        float ew = (e.type == 3) ? 26.0f : 16.0f;
                        float eh = (e.type == 3) ? 40.0f : 28.0f;
                        if (checkAABB(b.x - 4, b.y - 4, 8, 8, e.x - ew / 2, e.y - eh, ew, eh)) {
                            b.active = false;
                            e.hp -= (player.gunHeld == 2) ? 2 : 1;
                            if (sfxHit) Mix_PlayChannel(-1, sfxHit, 0);
                            if (e.hp <= 0) {
                                e.active = false;
                                if (sfxDie) Mix_PlayChannel(-1, sfxDie, 0);
                                pickups.push_back({(e.type == 1) ? 0 : 1, e.x, e.y - 12.0f, -120.0f, true});
                            }
                            break;
                        }
                    }
                } else {
                    if (player.invTimer <= 0.0f && checkAABB(b.x - 5, b.y - 5, 10, 10, player.x - 6, player.y - 24, 12, 24)) {
                        b.active = false;
                        player.hp--;
                        player.invTimer = 1.2f;
                        if (sfxHit) Mix_PlayChannel(-1, sfxHit, 0);
                        if (player.hp <= 0) resetLevelState(player, enemies, bullets, pickups, traps, boxes, bossSpawned, camX, bgmLevel);
                    }
                }
            }

            for (auto& p : pickups) {
                if (!p.active) continue;
                p.vy += 400.0f * dt;
                p.y += p.vy * dt;
                for (const auto& s : solids) {
                    if (p.x > s.x && p.x < s.x + s.w && p.vy >= 0 && p.y >= s.y && p.y <= s.y + 16) {
                        p.y = s.y;
                        p.vy = 0;
                    }
                }
                if (checkAABB(player.x - 8, player.y - 24, 16, 24, p.x - 8, p.y - 16, 16, 16)) {
                    p.active = false;
                    if (p.type == 0) {
                        player.hp = std::min(player.maxHp, player.hp + 1);
                        if (sfxCollect) Mix_PlayChannel(-1, sfxCollect, 0);
                    } else {
                        player.gold += 100;
                        if (sfxCoin) Mix_PlayChannel(-1, sfxCoin, 0);
                    }
                }
            }

            if (player.invTimer > 0.0f) player.invTimer -= dt;
            if (player.shotAnimTimer > 0.0f) player.shotAnimTimer -= dt;
            player.animTimer += dt * 10.0f;
        }

        // ==================== RENDERIZAÇÃO EM CAMADAS ====================
        glClearColor(32.0f / 255.0f, 32.0f / 255.0f, 205.0f / 255.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        drawTiledX(texSky, camX, 0.2f, 0.0f, 112.0f, (float)gameW);

        if (texForest2.id != 0) {
            drawTileLayer(texForest2, gridTrees, MAP_TREES.offsetX, MAP_TREES.offsetY,
                          MAP_TREES.cols, MAP_TREES.rows, camX, 0.65f, (float)gameW);
            drawTileLayer(texForest2, gridBushesA, MAP_BUSHES_A.offsetX, MAP_BUSHES_A.offsetY,
                          MAP_BUSHES_A.cols, MAP_BUSHES_A.rows, camX, 1.0f, (float)gameW);
            drawTileLayer(texForest2, gridBushesB, MAP_BUSHES_B.offsetX, MAP_BUSHES_B.offsetY,
                          MAP_BUSHES_B.cols, MAP_BUSHES_B.rows, camX, 1.0f, (float)gameW);
        } else {
            for (int tx = 0; tx < LEVEL_W; tx += 96) {
                float sx = tx - camX * 0.65f;
                if (sx < -40 || sx > gameW + 40) continue;
                drawRectColor(sx + 10, 70, 8, 130, 0.08f, 0.12f, 0.45f, 1.0f);
                drawRectColor(sx - 6,  45, 40, 45, 0.10f, 0.18f, 0.58f, 1.0f);
            }
        }

        if (texForest.id != 0) {
            drawTileLayer(texForest, gridTilesA, MAP_TILES_A.offsetX, MAP_TILES_A.offsetY,
                          MAP_TILES_A.cols, MAP_TILES_A.rows, camX, 1.0f, (float)gameW);
            drawTileLayer(texForest, gridTilesB, MAP_TILES_B.offsetX, MAP_TILES_B.offsetY,
                          MAP_TILES_B.cols, MAP_TILES_B.rows, camX, 1.0f, (float)gameW);
        } else {
            for (const auto& s : solids) {
                if (s.x + s.w < camX || s.x > camX + gameW) continue;
                if (s.jumpthru) {
                    drawRectColor(s.x - camX, s.y, s.w, 6.0f, 0.45f, 0.28f, 0.14f, 1.0f);
                    drawRectColor(s.x - camX, s.y, s.w, 2.0f, 0.25f, 0.55f, 0.20f, 1.0f);
                } else {
                    drawRectColor(s.x - camX, s.y, s.w, s.h, 0.26f, 0.16f, 0.09f, 1.0f);
drawRectColor(s.x - camX, s.y, s.w, 5.0f, 0.18f, 0.48f, 0.16f, 1.0f);
}
}
}
for (const auto& pr : props) {
if (pr.x + pr.w < camX - 64 || pr.x - pr.w > camX + gameW + 64) continue;
drawSprite(*pr.tex, 0, 0, pr.tex->w, pr.tex->h, pr.x - camX, pr.y, pr.w, pr.h, pr.ox, pr.oy, pr.flipX);
}
for (float tx = 2352.0f; tx < 2672.0f; tx += 16.0f) {
if (tx + 16 < camX || tx > camX + gameW) continue;
drawSprite(texBridge, 0, 0, 16, 16, tx - camX, 160.0f, 16, 16, 0, 0, false);
}
for (const auto& bx : boxes) {
if (!bx.active || bx.x < camX - 32 || bx.x > camX + gameW + 32) continue;
drawSprite(texSmashBox, 1, 1, 32, 16, bx.x - camX, bx.y, 32, 16, 0.5f, 1.0f, false);
}
for (const auto& t : traps) {
if (t.x < camX - 32 || t.x > camX + gameW + 32) continue;
int tx = t.closed ? 69 : 1;
int ty = t.closed ? 35 : 1;
drawSprite(texBearTrap, tx, ty, 32, 32, t.x - camX, t.y, 32, 32, 0.5f, 1.0f, false);
}
for (const auto& p : pickups) {
if (!p.active) continue;
if (p.type == 0) drawSprite(texHerb, 1, 1, 32, 32, p.x - camX, p.y, 24, 24, 0.5f, 0.8f, false);
else drawSprite(texCoin, 1, 1, 32, 32, p.x - camX, p.y, 24, 24, 0.5f, 1.0f, false);
}
const Enemy* activeBoss = nullptr;
for (const auto& e : enemies) {
if (!e.active) continue;
if (e.x < camX - 80 || e.x > camX + gameW + 80) continue;
if (e.type == 0) {
int f = ((int)e.animTimer) % 6;
drawSprite(texManuel, mWalk[f][0], mWalk[f][1], 40, 40, e.x - camX, e.y, 40, 40, 0.5f, 1.0f, !e.facingRight);
} else if (e.type == 1) {
int f = ((int)e.animTimer) % 4;
drawSprite(texDiego, dIdle[f][0], dIdle[f][1], 48, 48, e.x - camX, e.y, 48, 48, 0.375f, 1.0f, !e.facingRight);
} else if (e.type == 2) {
int f = ((int)e.animTimer) % 4;
drawSprite(texMaria, rWalk[f][0], rWalk[f][1], 40, 40, e.x - camX, e.y, 40, 40, 0.5f, 1.0f, !e.facingRight);
} else if (e.type == 3) {
activeBoss = &e;
int f = ((int)e.animTimer) % 5;
drawSprite(texChainsaw, cWalk[f][0], cWalk[f][1], 80, 80, e.x - camX, e.y, 80, 80, 0.775f, 1.0f, e.facingRight);
}
}
bool blinkHide = (player.invTimer > 0.0f && ((int)(player.invTimer * 20) % 2 == 0));
if (!blinkHide) {
if (!player.onGround) {
int jy = (player.vy < 0) ? 1 : 43;
drawSprite(texPlayer1, 43, jy, 40, 40, player.x - camX, player.y, 40, 40, 0.375f, 1.0f, !player.facingRight);
} else if (std::abs(player.vx) > 0.1f) {
int f = ((int)player.animTimer) % 5;
drawSprite(texPlayer0, pWalk[f][0], pWalk[f][1], 40, 40, player.x - camX, player.y, 40, 40, 0.375f, 1.0f, !player.facingRight);
} else {
int f = ((int)player.animTimer) % 4;
drawSprite(texPlayer0, pIdle[f][0], pIdle[f][1], 40, 40, player.x - camX, player.y, 40, 40, 0.375f, 1.0f, !player.facingRight);
}
Texture& armTex = (player.gunHeld == 2) ? texArmShot : texArmPistol;
int armX = (player.shotAnimTimer > 0.0f) ? 43 : 1;
int armY = (player.shotAnimTimer > 0.0f) ? 43 : 1;
drawSprite(armTex, armX, armY, 40, 40, player.x - camX, player.y - 15.0f, 40, 40, 0.375f, 0.625f, !player.facingRight);
}
for (const auto& b : bullets) {
if (!b.active) continue;
if (b.fromEnemy) {
drawSprite(texAxe, 0, 0, 24, 24, b.x - camX, b.y, 20, 20, 0.5f, 0.5f, b.vx < 0);
} else {
Texture& bTex = (player.gunHeld == 2) ? texBulletShot : texBullet;
drawSprite(bTex, 0, 0, 16, 16, b.x - camX, b.y, 16, 16, 0.5f, 0.5f, b.vx < 0);
}
}
// HUD Superior
drawSprite(texHudBack, 0, 0, 28, 27, 21, 20, 28, 27, 0.535f, 0.518f, false);
Texture& hudGun = (player.gunHeld == 2) ? texHudShot : texHudPistol;
drawSprite(hudGun, 0, 0, 23, 27, 18, 20, 23, 27, 0.521f, 0.518f, false);
drawSprite(texHudAmmo, 0, 0, 11, 6, 19, 38, 11, 6, 0.5f, 0.5f, false);
for (int i = 0; i < player.maxHp; ++i) {
float hx = 40.0f + i * 16.0f;
float hy = 9.0f;
drawRectColor(hx - 1, hy - 1, 13, 11, 0.05f, 0.05f, 0.05f, 0.9f);
if (i < player.hp) {
drawRectColor(hx,     hy + 1, 11, 6, 0.88f, 0.08f, 0.08f, 1.0f);
drawRectColor(hx + 1, hy,     3,  2, 0.88f, 0.08f, 0.08f, 1.0f);
drawRectColor(hx + 7, hy,     3,  2, 0.88f, 0.08f, 0.08f, 1.0f);
drawRectColor(hx + 2, hy + 7, 7,  2, 0.88f, 0.08f, 0.08f, 1.0f);
drawRectColor(hx + 4, hy + 9, 3,  1, 0.88f, 0.08f, 0.08f, 1.0f);
drawRectColor(hx + 2, hy + 2, 2,  2, 1.00f, 0.55f, 0.55f, 1.0f);
} else {
drawRectColor(hx + 1, hy + 1, 9, 7, 0.25f, 0.25f, 0.25f, 0.8f);
}
}
drawSprite(texHudCoinBk, 0, 0, 42, 11, 55, 28, 42, 11, 0.5f, 0.545f, false);
drawSprite(texHudCoin, 0, 0, 6, 8, 37, 28, 6, 8, 0.5f, 0.5f, false);
if (activeBoss) {
float bx = gameW - 60.0f;
drawSprite(texBossHud, 0, 0, 102, 21, bx, 16, 102, 21, 0.5f, 0.5f, false);
float ratio = (float)activeBoss->hp / (float)activeBoss->maxHp;
drawRectColor(bx - 42.0f, 12.0f, 84.0f * ratio, 8.0f, 0.85f, 0.1f, 0.1f, 1.0f);
}
if (paused) {
drawRectColor(0, 0, (float)gameW, (float)GAME_H, 0.0f, 0.0f, 0.0f, 0.65f);
drawSprite(texPause, 0, 0, 24, 6, gameW * 0.5f, GAME_H * 0.45f, 72, 18, 0.5f, 0.5f, false);
}
vglSwapBuffers(GL_FALSE);
oldPad = pad;
}
sceKernelExitProcess(0);
return 0;
}
