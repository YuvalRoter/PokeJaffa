#pragma once
#pragma once

#include "bagel.h"
#include <SDL3/SDL.h>
#include <string>
#include <vector>

namespace PokemonGame
{
    using bagel::ent_type;
    using bagel::Storage;
    using bagel::id_type;

    enum BattleState {
        ATTACK_SELECT,
        START_IDLE,
        TACKLE_MOVE,
        EMBER_MOVE,
        POISON_POWDER_MOVE,
        ENEMY_HIT,
        PLAYER_HIT,
        AI_ATTACK,
        MESSAGE_PLAYER_ATTACK,
        MESSAGE_ENEMY_ATTACK,
        MESSAGE_POISONED,
        POISON_TURN_TEXT,
        STATUS_TICK,
        FINAL_IDLE
    };

    enum AttackType {
        ATTACK_TACKLE,
        ATTACK_EMBER
    };

    // --- Component Definitions (Data-only structs) ---

    // Identity: Used to store names or unique tags. (Storage: Tag/Sparse)
    struct IdentityComponent {
        char name[24] = "Unknown";
    };

    // Health: Current and maximum hit points. (Storage: Sparse)
    struct HealthComponent {
        int hp = 100;
        int max_hp = 100;
    };

    // Stats: Base attributes like attack and defense. (Storage: Sparse)
    struct StatsComponent {
        int attack = 10;
        int defense = 10;
        int speed = 10;
    };

    struct StatusEffectComponent {
        static constexpr uint8_t Poison = 1;
        uint8_t mask = 0;
        int durationTimer = 0;
    };

    // Moveset: List of available moves for battle. (Storage: Packed)
    struct MovesetComponent {
        int move_ids[4] = {0, 0, 0, 0};
        int pp_current[4] = {0, 0, 0, 0};
    };

    // Party: Entities (Pokemon) owned by a trainer. (Storage: Sparse)
    struct PartyComponent {std::vector<id_type> members;};

    // Combatants: Active participants in a battle arena. (Storage: Packed)
    struct CombatantsComponent {id_type active_ids[2];};

    // --- ECS Tags for Battle Identification ---
    struct PlayerTag {};
    struct EnemyTag {};
    struct EmberFxTag {};
    struct PoisonDropTag {
        float xOffsetPct;
        float delay;
    };

    // --- Core ECS State Components ---
    // Note: We use char arrays instead of std::string because Bagel's DynamicBag uses malloc/free
    // which breaks complex object constructors/destructors during raw memory allocations.
    struct BattleManagerComponent {
        BattleState currentState = ATTACK_SELECT;
        BattleState previousState = ATTACK_SELECT;
        AttackType currentAttack = ATTACK_TACKLE;
        bool playerTurnPending = false;
        bool enemyTurnPending = false;
        bool poisonTargetIsEnemy = false;
        bool poisonTickTargetIsEnemy = false;
        bool enemyPoisonChecked = false;
        bool playerPoisonChecked = false;
        int activeMoveId = 0;
        float stateTimer = 0.0f;
        float idleTimer = 0.0f;
        char messageText[64] = "";
    };

    struct CombatVisualComponent {
        float currentHP = 1.0f;
        float startHP = 1.0f;
        float targetHP = 1.0f;
        float yOffset = 0.0f;
        SDL_FRect baseDst{};
    };

    struct UIDataComponent {
        id_type msgBoxId = -1;
        id_type msgBoxAltId = -1;
        id_type dotId = -1;
        id_type typeNormalId = -1;
        id_type typeFireId = -1;
    };

    struct ControllerComponent {}; // Indicates if entity can be controlled

    // Status tags
    struct PoisonTag { int turnsLeft = 3; }; // 10% max HP per round, 3 rounds total
    struct BurnTag   {};
    struct ParalyzeTag {};

    // Sprite: drawable rect bound to a texture. (Storage: Packed)
    struct SpriteComponent {
        SDL_Texture* tex = nullptr;
        SDL_FRect src{};
        SDL_FRect dst{};
        int z = 0;          // draw order, low first
        bool visible = true;
        Uint8 r = 255;      // Color modulation channels mapped into the component
        Uint8 g = 255;
        Uint8 b = 255;
    };

    // Animation: drives frame stepping on a SpriteComponent's src rect. (Storage: Packed)
    struct AnimationComponent {
        float frameTime = 0.1f;   // seconds per frame
        float timer = 0.0f;
        int currentFrame = 0;
        int totalFrames = 1;
        float srcStartY = 0.0f;
        float srcStepY = 0.0f;    // pixels per frame on the sheet
        float startDelay = 0.0f;
        bool loop = false;
        bool done = false;
        // Optional falling motion (poison powder drops)
        float dstStartY = 0.0f;
        float dstFallDistance = 0.0f; // 0 means no fall
    };

    // StatusIcon: links a status badge sprite to its owner Pokemon. (Storage: Sparse)
    struct StatusIconComponent {
        id_type ownerId = -1;
    };

    ent_type createTrainer(const std::string& name);
    ent_type createBattleArena();

    class BattleSystem {};

    /**
     * @brief Pure ECS system that processes recurring tick damage from active status conditions.
     * Iterates all live entities with HealthComponent. PoisonTag carries a turnsLeft counter
     * and inflicts 10% of max HP per round for 3 rounds, then removes itself. BurnTag still
     * deals fixed 10 HP per tick.
     * @see PokemonGame::PoisonTag, PokemonGame::BurnTag, PokemonGame::HealthComponent
     */
    void runStatusSystem();
    void applyStatusEffect(bagel::Entity entity, uint8_t statusMask, int durationTurns);

    /**
     * @brief Probabilistic AI decision engine for the enemy active combatant.
     * If the target already has PoisonTag, the AI does not reapply poison and returns Tackle (slot 0).
     * Otherwise: HP >= 50% rolls 70% status (slot 1) / 30% strike (slot 0); HP < 50% panics with
     * 80% strike / 20% status.
     * @param enemy The active enemy entity making the tactical choice.
     * @param target The opposing entity (checked for existing poison).
     * @return int The framework Entity ID of the selected move from the entity's moveset pool.
     * @see PokemonGame::MovesetComponent, PokemonGame::HealthComponent, PokemonGame::PoisonTag
     */
    int AiEnemy(bagel::Entity enemy, bagel::Entity target);

    /**
     * @brief Determines which entity takes their turn first in a 1v1 combat round.
     * Combines a random 1d6 dice roll with the entity's speed statistic.
     * Resolves identical score ties using a 50/50 random coin toss.
     * @param player The player's Pokemon entity to evaluate.
     * @param enemy The enemy's Pokemon entity to evaluate.
     * @return true If the player wins initiative and attacks first.
     * @return false If the enemy wins initiative and attacks first.
     * @see PokemonGame::StatsComponent
     */
    bool determineIfPlayerGoesFirst(bagel::Entity player, bagel::Entity enemy);

    /**
     * @brief Calculates and inflicts combat damage from an attacker to a defender entity.
     * Reconstructs the temporary move entity from its ID to fetch its base power data.
     * Applies the core battle equation formula: (Attacker Attack + Move Power) - Defender Defense.
     * Guarantees a minimum threshold of 1 damage and safely clamps target health at 0.
     * @param attacker The entity executing the active move.
     * @param defender The target entity receiving the incoming damage.
     * @param moveEntityId The dynamic system Entity ID of the static move being cast.
     * @see PokemonGame::HealthComponent, PokemonGame::StatsComponent, PokemonGame::MoveStats
     */
    void calculateAndApplyDamage(bagel::Entity attacker, bagel::Entity defender, int moveEntityId);

    // --- Pure ECS Systems ---

    /**
     * @brief Processes raw SDL input events to drive player decisions.
     * Extracts battle commands during the ATTACK_SELECT state, updates move selections,
     * and triggers the transition into the attack sequences within the BattleManagerComponent.
     * @param ev The SDL_Event captured from the main application loop.
     * @see PokemonGame::BattleManagerComponent
     */
    void inputSystem(const SDL_Event& ev);

    /**
     * @brief Core logic state machine processor for the battle sequence.
     * Advances timers, resolves state transitions (e.g., ATTACK_SELECT to TACKLE_MOVE),
     * manages turn resolution, triggers status ticks, and schedules visual FX animations.
     * @param dt Delta time in seconds since the last frame.
     * @see PokemonGame::BattleManagerComponent
     */
    void battleLogicSystem(float dt);

    /**
     * @brief Interpolates and updates visual aspects of combatants based on the logical battle state.
     * Handles linear HP bar target calculations, attack lunges, hit shaking (x/y offsets),
     * and sine-wave color modulation pulses for status effects like poison.
     * @param dt Delta time in seconds since the last frame.
     * @see PokemonGame::CombatVisualComponent, PokemonGame::SpriteComponent
     */
    void combatVisualsSystem(float dt);

    /**
     * @brief Manages the logical visibility and positioning of contextual UI elements.
     * Automatically toggles text boxes, menu cursors, and attack type indicators depending
     * on the current battle phase and selected action.
     * @see PokemonGame::UIDataComponent
     */
    void uiLogicSystem();

    /**
     * @brief Direct rendering pass for dynamic text and specific HUD elements.
     * Draws HP bars and string allocations over the pre-rendered ECS sprite layers,
     * ensuring UI elements always appear on top of the action.
     * @param ren The active SDL_Renderer.
     * @param uiTex The texture atlas containing UI graphical assets.
     */
    void uiRenderSystem(SDL_Renderer* ren, SDL_Texture* uiTex);

    /**
     * @brief Renders every entity that has a SpriteComponent, ordered by their Z-index.
     * Applies active color modulation (RGB) and draws to the SDL_Renderer.
     * @param ren The active SDL_Renderer.
     */
    void renderSpriteSystem(SDL_Renderer* ren);

    /**
     * @brief Advances each AnimationComponent by dt seconds.
     * Steps source rectangles for sprite-sheet animations and lerps destination Y
     * when dstFallDistance is non-zero (used for falling poison powder drops).
     * @param dt Seconds since last frame.
     */
    void animationSystem(float dt);

    /**
     * @brief Syncs each StatusIconComponent entity's sprite visibility to its owner's PoisonTag presence.
     */
    void statusIconSystem();

    // Font Helpers encapsulated inside the model architecture
    void InitFont();
    void RenderText(SDL_Renderer* ren, SDL_Texture* tex, const std::string& text, float x, float y, float scale);

    /**
     * @brief Utility mathematical function to handle linear interpolation (Lerp) for HP bars over time.
     */
    void UpdateHP(float& currentHP, float startHP, float targetHP, float stateTimer, float duration);

    struct MoveStats {
        char name[24];
        int power;
        int type;   // 0 = Normal, 1 = Fire, 2 = Poison
        int max_pp; // Static maximum PP property for this move
    };

    inline const MoveStats MOVE_DATABASE[] = {
        {"TACKLE", 15, 0},        // ID 0
        {"EMBER", 30, 1},         // ID 1
        {"POISON POWDER", 0, 2}   // ID 2
    };
}

namespace bagel
{
    template <> struct Storage<PokemonGame::IdentityComponent> : NoInstance { using type = SparseStorage<PokemonGame::IdentityComponent>; };
    template <> struct Storage<PokemonGame::HealthComponent> : NoInstance { using type = SparseStorage<PokemonGame::HealthComponent>; };
    template <> struct Storage<PokemonGame::StatsComponent> : NoInstance { using type = SparseStorage<PokemonGame::StatsComponent>; };
    template <> struct Storage<PokemonGame::PartyComponent> : NoInstance { using type = SparseStorage<PokemonGame::PartyComponent>; };
    template <> struct Storage<PokemonGame::MovesetComponent> : NoInstance { using type = PackedStorage<PokemonGame::MovesetComponent>; };
    template <> struct Storage<PokemonGame::CombatantsComponent> : NoInstance { using type = PackedStorage<PokemonGame::CombatantsComponent>; };
    template <> struct Storage<PokemonGame::StatusEffectComponent> : NoInstance { using type = PackedStorage<PokemonGame::StatusEffectComponent>; };
    template <> struct Storage<PokemonGame::PoisonTag>   : NoInstance { using type = PackedStorage<PokemonGame::PoisonTag>; };
    template <> struct Storage<PokemonGame::BurnTag>     : NoInstance { using type = TaggedStorage<PokemonGame::BurnTag>; };
    template <> struct Storage<PokemonGame::ParalyzeTag> : NoInstance { using type = TaggedStorage<PokemonGame::ParalyzeTag>; };

    // Visual storages
    template <> struct Storage<PokemonGame::SpriteComponent>     : NoInstance { using type = PackedStorage<PokemonGame::SpriteComponent>; };
    template <> struct Storage<PokemonGame::AnimationComponent>  : NoInstance { using type = PackedStorage<PokemonGame::AnimationComponent>; };
    template <> struct Storage<PokemonGame::StatusIconComponent> : NoInstance { using type = SparseStorage<PokemonGame::StatusIconComponent>; };

    // New Storage specializations for full architectural compliance
    template <> struct Storage<PokemonGame::PlayerTag>           : NoInstance { using type = TaggedStorage<PokemonGame::PlayerTag>; };
    template <> struct Storage<PokemonGame::EnemyTag>            : NoInstance { using type = TaggedStorage<PokemonGame::EnemyTag>; };
    template <> struct Storage<PokemonGame::EmberFxTag>          : NoInstance { using type = TaggedStorage<PokemonGame::EmberFxTag>; };
    template <> struct Storage<PokemonGame::PoisonDropTag>       : NoInstance { using type = PackedStorage<PokemonGame::PoisonDropTag>; };
    template <> struct Storage<PokemonGame::BattleManagerComponent> : NoInstance { using type = SparseStorage<PokemonGame::BattleManagerComponent>; };
    template <> struct Storage<PokemonGame::CombatVisualComponent>  : NoInstance { using type = PackedStorage<PokemonGame::CombatVisualComponent>; };
    template <> struct Storage<PokemonGame::UIDataComponent>        : NoInstance { using type = SparseStorage<PokemonGame::UIDataComponent>; };
    template <> struct Storage<PokemonGame::ControllerComponent>    : NoInstance { using type = TaggedStorage<PokemonGame::ControllerComponent>; };
}