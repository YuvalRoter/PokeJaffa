#include "bagel.h"
#include "PokemonModel.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3_image/SDL_image.h>
#include <string>

struct GameTextures {
    SDL_Texture* bg = nullptr;
    SDL_Texture* ui = nullptr;
    SDL_Texture* player = nullptr;
    SDL_Texture* enemy = nullptr;
    SDL_Texture* enemyText = nullptr;
    SDL_Texture* playerText = nullptr;
    SDL_Texture* types = nullptr;
    SDL_Texture* moves = nullptr;
};

GameTextures LoadAllTextures(SDL_Renderer* ren) {
    GameTextures tex;
    tex.bg = IMG_LoadTexture(ren, "res/BattleBack.png");

    auto loadTextureKeyed = [&](const char* path, Uint8 r, Uint8 g, Uint8 b) -> SDL_Texture* {
        SDL_Surface* surf = IMG_Load(path);
        if (!surf) return nullptr;
        SDL_SetSurfaceColorKey(surf, true, SDL_MapSurfaceRGB(surf, r, g, b));
        SDL_Texture* t = SDL_CreateTextureFromSurface(ren, surf);
        SDL_DestroySurface(surf);
        return t;
    };

    tex.ui = loadTextureKeyed("res/Battle.png", 255, 255, 255);
    tex.player = loadTextureKeyed("res/Pokemon.png", 200, 200, 168);
    tex.enemy = loadTextureKeyed("res/Pokemon.png", 200, 200, 168);
    tex.enemyText = loadTextureKeyed("res/Pokemon.png", 152, 152, 184);
    tex.playerText = loadTextureKeyed("res/Pokemon.png", 152, 152, 184);
    tex.types = loadTextureKeyed("res/Type.png", 152, 152, 184);
    tex.moves = loadTextureKeyed("res/Moves.png", 34, 177, 76);

    return tex;
}

void SetupEntities(const GameTextures& tex) {
    using namespace PokemonGame;

    // Create central state tracking manager entity
    auto battleManager = bagel::Entity::create();
    battleManager.add(BattleManagerComponent{});

    // Create static metadata move entities
    auto tackleMove = bagel::Entity::create();
    tackleMove.add(MoveStats{"TACKLE", 20, 0, 30});

    auto emberMove = bagel::Entity::create();
    emberMove.add(MoveStats{"EMBER", 30, 1, 15});

    auto poisonMove = bagel::Entity::create();
    poisonMove.add(MoveStats{"POISON POWDER", 0, 2, 20});

    SDL_FRect playerDstBase = { 68.0f, 234.0f, 190.0f, 190.0f };
    SDL_FRect enemyDstBase = { 483.0f, 64.0f, 160.0f, 160.0f };

    // Player Entity Setup
    auto playerEntity = bagel::Entity::create();
    playerEntity.addAll(
        PlayerTag{},
        CombatVisualComponent{1.0f, 1.0f, 1.0f, 0.0f, playerDstBase},
        IdentityComponent{"CHARMANDER"},
        HealthComponent{100, 100},
        StatsComponent{15, 10, 12},
        MovesetComponent{{tackleMove.entity().id, emberMove.entity().id, 0, 0}, {30, 15, 0, 0}}
    );
    playerEntity.add(SpriteComponent{tex.player, { 405.0f, 55.0f, 50.0f, 45.0f }, playerDstBase, 5, true});

    // Enemy Entity Setup
    auto enemyEntity = bagel::Entity::create();
    enemyEntity.addAll(
        EnemyTag{},
        CombatVisualComponent{1.0f, 1.0f, 1.0f, 0.0f, enemyDstBase},
        IdentityComponent{"CATERPIE"},
        HealthComponent{60, 60},
        StatsComponent{10, 8, 10},
        MovesetComponent{{tackleMove.entity().id, poisonMove.entity().id, 0, 0}, {30, 20, 0, 0}}
    );
    enemyEntity.add(SpriteComponent{tex.enemy, { 1185.0f, 55.0f, 50.0f, 45.0f }, enemyDstBase, 5, true});

    // Environmental / Static UI Entities
    bagel::Entity::create().add(SpriteComponent{tex.bg, { 268.0f, 4.0f, 216.0f, 112.0f }, { 0.0f, -80.0f, 800.0f, 500.0f }, 0, true});
    bagel::Entity::create().add(SpriteComponent{tex.ui, { 3.0f, 3.0f, 100.0f, 30.0f }, { 40.0f, 40.0f, 280.0f, 89.0f }, 10, true});
    bagel::Entity::create().add(SpriteComponent{tex.ui, { 3.0f, 44.0f, 104.0f, 37.0f }, { 460.0f, 300.0f, 300.0f, 106.0f }, 10, true});
    bagel::Entity::create().add(SpriteComponent{tex.playerText, { 402.0f, 12.0f, 57.0f, 14.0f }, { 499.0f, 312.0f, 114.0f, 28.0f }, 20, true});
    bagel::Entity::create().add(SpriteComponent{tex.enemyText, { 1182.0f, 12.0f, 57.0f, 14.0f }, { 55.0f, 53.0f, 114.0f, 28.0f }, 20, true});

    // Dynamic Context-Driven UI Entities
    auto msgBox = bagel::Entity::create();
    msgBox.add(SpriteComponent{tex.ui, { 293.0f, 2.0f, 250.0f, 50.0f }, { -13.0f, 415.0f, 830.0f, 184.0f }, 10, true});

    auto msgBoxAlt = bagel::Entity::create();
    msgBoxAlt.add(SpriteComponent{tex.ui, { 298.0f, 55.0f, 250.0f, 50.0f }, { 2.0f, 415.0f, 834.0f, 184.0f }, 10, false});

    auto dot = bagel::Entity::create();
    dot.add(SpriteComponent{tex.ui, { 266.0f, 2.0f, 9.0f, 12.0f }, { 30.0f, 475.0f, 20.0f, 18.0f }, 20, true});

    auto tNormal = bagel::Entity::create();
    tNormal.add(SpriteComponent{tex.types, { 0.0f, 0.0f, 31.0f, 15.0f }, { 635.0f, 515.0f, 120.0f, 55.0f }, 20, true});

    auto tFire = bagel::Entity::create();
    tFire.add(SpriteComponent{tex.types, { 64.0f, 32.0f, 31.0f, 15.0f }, { 635.0f, 515.0f, 120.0f, 55.0f }, 20, false});

    // Bind UI IDs together inside the system via a UIDataComponent aggregate
    battleManager.add(UIDataComponent{msgBox.entity().id, msgBoxAlt.entity().id, dot.entity().id, tNormal.entity().id, tFire.entity().id});

    // Status Badges
    SDL_FRect statusPoisonSrc = { 5.0f, 80.0f, 21.0f, 8.0f };
    auto enemyPoisonIcon = bagel::Entity::create();
    enemyPoisonIcon.addAll(SpriteComponent{tex.types, statusPoisonSrc, { 500.0f, 345.0f, 45.0f, 20.0f }, 15, false}, StatusIconComponent{enemyEntity.entity().id});

    auto playerPoisonIcon = bagel::Entity::create();
    playerPoisonIcon.addAll(SpriteComponent{tex.types, statusPoisonSrc, { 500.0f, 345.0f, 45.0f, 20.0f }, 15, false}, StatusIconComponent{playerEntity.entity().id});

    // Pre-create and allocate visual FX entities
    auto emberFxEntity = bagel::Entity::create();
    emberFxEntity.add(EmberFxTag{});
    emberFxEntity.addAll(SpriteComponent{tex.moves, { 86.0f, 270.0f, 30.0f, 30.0f }, enemyDstBase, 6, false}, AnimationComponent{0.2f, 0.0f, 0, 5, 270.0f, 30.0f, 0.0f, false, true});

    struct PoisonDropInit { float xOffsetPct; float delay; };
    const PoisonDropInit poisonDrops[8] = {
        {0.15f, 0.0f}, {0.40f, 0.2f}, {0.85f, 0.1f},
        {0.30f, 0.5f}, {0.70f, 0.3f},
        {0.20f, 1.0f}, {0.50f, 0.7f}, {0.80f, 0.9f}
    };
    for (int i = 0; i < 8; ++i) {
        auto dropEntity = bagel::Entity::create();
        dropEntity.add(PoisonDropTag{poisonDrops[i].xOffsetPct, poisonDrops[i].delay});
        dropEntity.addAll(SpriteComponent{tex.moves, { 511.0f, 684.0f, 8.0f, 16.0f }, { 0.0f, 0.0f, 8.0f * 2.5f, 16.0f * 2.5f }, 6, false}, AnimationComponent{2.0f / 7.0f, 0.0f, 0, 7, 684.0f, 17.0f, 0.0f, false, true});
    }
}

// ==========================================
// MAIN EXECUTION
// ==========================================
int main(int argc, char* argv[]) {
    if (!SDL_Init(SDL_INIT_VIDEO)) return -1;

    SDL_Window* win;
    SDL_Renderer* ren;
    if (!SDL_CreateWindowAndRenderer("Pokemon Battle POC", 800, 600, 0, &win, &ren)) return -1;

    GameTextures textures = LoadAllTextures(ren);
    PokemonGame::InitFont();
    SetupEntities(textures);

    bool running = true;
    SDL_Event ev;

    // Time calculations variables for dynamic frame-rate step delta
    Uint64 lastTime = SDL_GetTicks();
    int frameCount = 0;
    float fpsTimer = 0.0f;

    while (running) {
        // --- Calculate Dynamic Delta Time ---
        Uint64 currentTime = SDL_GetTicks();
        float dt = (currentTime - lastTime) / 1000.0f; // Turn ms into seconds
        lastTime = currentTime;

        // Cap upper threshold to avoid huge physics warp jumps on context hang
        if (dt > 0.1f) dt = 0.1f;

        // --- Calculate and Display Window Title FPS Tracker ---
        frameCount++;
        fpsTimer += dt;
        if (fpsTimer >= 1.0f) {
            int currentFps = static_cast<int>(frameCount / fpsTimer);
            std::string title = "Pokemon Battle POC - FPS: " + std::to_string(currentFps);
            SDL_SetWindowTitle(win, title.c_str());

            frameCount = 0;
            fpsTimer = 0.0f;
        }

        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT) running = false;
            PokemonGame::inputSystem(ev);
        }

        // --- Pure ECS Architecture Update Passes ---
        PokemonGame::battleLogicSystem(dt);
        PokemonGame::combatVisualsSystem(dt);
        PokemonGame::uiLogicSystem();

        // --- Pure ECS Render Output Systems ---
        SDL_RenderClear(ren);
        PokemonGame::animationSystem(dt);
        PokemonGame::statusIconSystem();
        PokemonGame::renderSpriteSystem(ren);
        PokemonGame::uiRenderSystem(ren, textures.ui);
        SDL_RenderPresent(ren);

        SDL_Delay(16); // Clamp upper limit frame execution loop roughly at 60 FPS
    }

    SDL_DestroyTexture(textures.bg);
    SDL_DestroyTexture(textures.ui);
    SDL_DestroyTexture(textures.player);
    SDL_DestroyTexture(textures.enemy);
    SDL_DestroyTexture(textures.enemyText);
    SDL_DestroyTexture(textures.playerText);
    SDL_DestroyTexture(textures.moves);
    SDL_DestroyTexture(textures.types);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}