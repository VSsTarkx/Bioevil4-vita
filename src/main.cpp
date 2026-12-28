#include <vitasdk.h>
#include <vitaGL.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_mixer.h>
#include <cmath>
#include <vector>
#include <string>

// Resolução interna exata extraída do data.js
const int GAME_W = 256;
const int GAME_H = 240;

// Resolução da tela do PS Vita
const int VITA_W = 960;
const int VITA_H = 544;

struct Texture {
    GLuint id;
    int w, h;
};

struct Player {
    float x = 144.0f;
    float y = 184.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    bool onGround = false;
    bool facingRight = true;
    int hp = 3;
    int gunHeld = 1; // 0: baby, 1: pistol, 2: shotgun, 3: tmp
    int ammo = 6;
    float animTimer = 0.0f;
    int animFrame = 0;
};

struct Bullet {
    float x, y;
    float vx, vy;
    bool active;
};

// Carrega PNG do app0:assets/ como textura OpenGL Pixel-Art (GL_NEAREST)
Texture loadTexture(const char* filename) {
    Texture tex = {0, 0, 0};
    SDL_Surface* surf = IMG_Load(filename);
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

// Desenha um recorte específico do sprite sheet (baseado nas coordenadas x, y, w, h do data.js)
void drawSpriteFrame(const Texture& tex, int srcX, int srcY, int srcW, int srcH,
                     float dstX, float dstY, float originX, float originY, bool flipX) {
    if (tex.id == 0) return;

    float u1 = (float)srcX / tex.w;
    float v1 = (float)srcY / tex.h;
    float u2 = (float)(srcX + srcW) / tex.w;
    float v2 = (float)(srcY + srcH) / tex.h;

    if (flipX) std::swap(u1, u2);

    float x1 = dstX - (srcW * originX);
    float y1 = dstY - (srcH * originY);
    float x2 = x1 + srcW;
    float y2 = y1 + srcH;

    glBindTexture(GL_TEXTURE_2D, tex.id);
    glBegin(GL_QUADS);
        glTexCoord2f(u1, v1); glVertex2f(x1, y1);
        glTexCoord2f(u2, v1); glVertex2f(x2, y1);
        glTexCoord2f(u2, v2); glVertex2f(x2, y2);
        glTexCoord2f(u1, v2); glVertex2f(x1, y2);
    glEnd();
}

int main(int argc, char* argv[]) {
    // 1. Inicializa vitaGL e SDL2 Audio/Image
    vglInit(0x800000);
    SDL_Init(SDL_INIT_AUDIO);
    IMG_Init(IMG_INIT_PNG);
    Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048);

    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);

    // 2. Configura Viewport centralizado mantendo a proporção 256x240 no PS Vita
    // Escala 2.266x -> 580x544 centralizado em 960x544 (offset X = 190)
    int viewW = (int)(GAME_W * ((float)VITA_H / GAME_H));
    int viewX = (VITA_W - viewW) / 2;
    glViewport(viewX, 0, viewW, VITA_H);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, GAME_W, GAME_H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glEnable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // 3. Carrega assets extraídos do package.nw (coloque-os na pasta assets/ do repo)
    Texture texPlayer0 = loadTexture("app0:assets/player-sheet0.png");
    Texture texArmPistol = loadTexture("app0:assets/armpistol-sheet0.png");
    Texture texBullet = loadTexture("app0:assets/bulletpistol-sheet0.png");
    Texture texBg = loadTexture("app0:assets/tiledbackground.png");

    Mix_Chunk* sfxShoot = Mix_LoadWAV("app0:assets/shoot.ogg");
    Mix_Chunk* sfxJump = Mix_LoadWAV("app0:assets/jump003.ogg");
    Mix_Music* bgm = Mix_LoadMUS("app0:assets/Level_II-003.ogg");
    if (bgm) Mix_PlayMusic(bgm, -1);

    Player player;
    std::vector<Bullet> bullets;

    SceCtrlData pad, oldPad;
    memset(&oldPad, 0, sizeof(oldPad));

    // Coordenadas dos 4 frames de Idle do player-sheet0.png (extraídas do data.js)
    const int idleFrames[4][2] = {{1, 1}, {43, 1}, {85, 1}, {1, 43}};
    // Coordenadas dos frames de Walk do player-sheet0.png
    const int walkFrames[5][2] = {{43, 43}, {85, 43}, {1, 85}, {43, 85}, {85, 85}};

    float dt = 1.0f / 60.0f;
    const float floorY = 192.0f; // Altura base do chão na Fase 1

    while (1) {
        sceCtrlPeekBufferPositive(0, &pad, 1);
        uint32_t pressed = pad.buttons & ~oldPad.buttons;

        // Sair com START + SELECT
        if ((pad.buttons & SCE_CTRL_START) && (pad.buttons & SCE_CTRL_SELECT)) break;

        // Movimentação (D-Pad ou Analógico Esquerdo)
        player.vx = 0.0f;
        if ((pad.buttons & SCE_CTRL_LEFT) || pad.lx < 80) {
            player.vx = -90.0f;
            player.facingRight = false;
        }
        if ((pad.buttons & SCE_CTRL_RIGHT) || pad.lx > 175) {
            player.vx = 90.0f;
            player.facingRight = true;
        }

        // Pulo (Botão X)
        if ((pressed & SCE_CTRL_CROSS) && player.onGround) {
            player.vy = -250.0f;
            player.onGround = false;
            if (sfxJump) Mix_PlayChannel(-1, sfxJump, 0);
        }

        // Atirar (Botão Quadrado ou R1)
        if ((pressed & SCE_CTRL_SQUARE) || (pressed & SCE_CTRL_RTRIGGER)) {
            if (sfxShoot) Mix_PlayChannel(-1, sfxShoot, 0);
            Bullet b;
            b.x = player.x + (player.facingRight ? 15.0f : -15.0f);
            b.y = player.y - 18.0f;
            b.vx = player.facingRight ? 300.0f : -300.0f;
            b.vy = 0.0f;
            b.active = true;
            bullets.push_back(b);
        }

        // Física simples do jogador
        player.vy += 650.0f * dt; // Gravidade
        player.x += player.vx * dt;
        player.y += player.vy * dt;

        if (player.y >= floorY) {
            player.y = floorY;
            player.vy = 0.0f;
            player.onGround = true;
        }

        // Atualiza projéteis
        for (auto& b : bullets) {
            if (!b.active) continue;
            b.x += b.vx * dt;
            if (b.x < 0 || b.x > GAME_W) b.active = false;
        }

        // Atualiza animação
        player.animTimer += dt * 10.0f;

        // Renderização
        glClearColor(0.12f, 0.12f, 0.80f, 1.0f); // Cor de fundo [32, 32, 205] do data.js
        glClear(GL_COLOR_BUFFER_BIT);

        // Fundo
        drawSpriteFrame(texBg, 0, 0, texBg.w, texBg.h, 0, 0, 0.0f, 0.0f, false);

        // Jogador (Origem X=0.375, Y=1.0 conforme data.js)
        int srcX = 1, srcY = 1;
        if (std::abs(player.vx) > 0.1f) {
            int f = ((int)player.animTimer) % 5;
            srcX = walkFrames[f][0];
            srcY = walkFrames[f][1];
        } else {
            int f = ((int)player.animTimer) % 4;
            srcX = idleFrames[f][0];
            srcY = idleFrames[f][1];
        }
        drawSpriteFrame(texPlayer0, srcX, srcY, 40, 40, player.x, player.y, 0.375f, 1.0f, !player.facingRight);

        // Braço com pistola (Origem X=0.375, Y=0.625 conforme data.js)
        drawSpriteFrame(texArmPistol, 1, 1, 40, 40, player.x, player.y - 15.0f, 0.375f, 0.625f, !player.facingRight);

        // Balas
        for (const auto& b : bullets) {
            if (b.active) {
                drawSpriteFrame(texBullet, 0, 0, 16, 16, b.x, b.y, 0.5f, 0.5f, b.vx < 0);
            }
        }

        vglSwapBuffers(GL_FALSE);
        oldPad = pad;
    }

    vglEnd();
    sceKernelExitProcess(0);
    return 0;
}
