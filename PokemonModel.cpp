#include "PokemonModel.h"
#include <cstring>
#include <algorithm>
#include <vector>
#include <cmath>
#include <unordered_map>

namespace PokemonGame
{
    // Font mapping data structures relocated into proper scope
    std::unordered_map<char, SDL_FRect> fontMap;

    void InitFont() {
        fontMap.clear();
        float upperX = 170.0f;
        float upperY = 122.0f;
        float upperW = 6.0f;
        float upperH = 11.0f;
        float upperStepX = 7.0f;

        std::string upperRow = "ABCDEFGHIJKLMNOPQRSTUVWXYZ.,";
        for (int i = 0; i < (int)upperRow.length(); ++i) {
            char c = upperRow[i];
            fontMap[c] = { upperX + (i * upperStepX), upperY, upperW, upperH };
        }

        float numX = 170.0f;
        float numY = 157.0f;
        float numW = 6.0f;
        float numH = 10.0f;
        float numStepX = 7.0f;

        std::string numRow = "0123456789";
        for (int i = 0; i < (int)numRow.length(); ++i) {
            char c = numRow[i];
            fontMap[c] = { numX + (i * numStepX), numY, numW, numH };
        }
    }

    void RenderText(SDL_Renderer* ren, SDL_Texture* tex, const std::string& text, float x, float y, float scale) {
        if (!tex) return;
        float currentX = x;
        for (char c : text) {
            if (fontMap.count(c)) {
                SDL_FRect src = fontMap[c];
                SDL_FRect dst = { currentX, y, src.w * scale, src.h * scale };
                SDL_RenderTexture(ren, tex, &src, &dst);
                currentX += (src.w + 1.0f) * scale;
            } else if (c == ' ') {
                currentX += (6.0f * scale);
            }
        }
    }

    void UpdateHP(float& currentHP, float startHP, float targetHP, float stateTimer, float duration) {
        if (stateTimer >= duration) {
            currentHP = targetHP;
        } else {
            float progress = stateTimer / duration;
            currentHP = startHP + (targetHP - startHP) * progress;
        }
    }

    ent_type createTrainer(const std::string& name) {
        ent_type trainer = bagel::World::createEntity();

        IdentityComponent id{};
        std::strncpy(id.name, name.c_str(), sizeof(id.name) - 1);

        Storage<IdentityComponent>::type::add(trainer, id);
        Storage<PartyComponent>::type::add(trainer, {});
        Storage<ControllerComponent>::type::add(trainer, {}); // Tag component

        return trainer;
    }

    ent_type createBattleArena() {
        ent_type arena = bagel::World::createEntity();

        Storage<IdentityComponent>::type::add(arena, {"Battle Arena"});
        Storage<CombatantsComponent>::type::add(arena, {});

        return arena;
    }

    void runStatusSystem() {
        for (auto e = bagel::Entity::first(); !e.eof(); e.next()) {
            if (!e.has<HealthComponent>()) continue;
            auto& health = e.get<HealthComponent>();

            // Poison: 10% max HP per round, 3 rounds total
            if (e.has<PoisonTag>()) {
                auto& poison = e.get<PoisonTag>();
                int dmg = health.max_hp / 10;
                if (dmg < 1) dmg = 1;
                health.hp -= dmg;
                poison.turnsLeft--;
                if (poison.turnsLeft <= 0) e.del<PoisonTag>();
            }
            if (e.has<BurnTag>()) {
                health.hp -= 10;
            }
            if (health.hp < 0) health.hp = 0;
        }
    }

    int AiEnemy(bagel::Entity enemy, bagel::Entity target) {
        auto& health = enemy.get<HealthComponent>();
        auto& moves  = enemy.get<MovesetComponent>();

        // No-stack: if the target is already poisoned, don't reapply, just Tackle
        if (target.has<PoisonTag>()) return moves.move_ids[0];

        float hpPercent = static_cast<float>(health.hp) / health.max_hp;
        int randomValue = std::rand() % 100;

        if (hpPercent >= 0.5f) {
            // High health behavior: 70% chance for status move (stored in slot 1)
            if (randomValue < 70) return moves.move_ids[1];
            return moves.move_ids[0];
        } else {
            // Low health panic behavior: 80% chance for direct attack (stored in slot 0)
            if (randomValue < 80) return moves.move_ids[0];
            return moves.move_ids[1];
        }
    }

    bool determineIfPlayerGoesFirst(bagel::Entity player, bagel::Entity enemy) {
        auto& playerStats = player.get<StatsComponent>();
        auto& enemyStats  = enemy.get<StatsComponent>();

        int playerRoll = (std::rand() % 6) + 1; // 1d6
        int enemyRoll  = (std::rand() % 6) + 1; // 1d6

        int playerScore = playerRoll + playerStats.speed;
        int enemyScore  = enemyRoll + enemyStats.speed;

        if (playerScore == enemyScore) {
            return (std::rand() % 2) == 0; // 50/50 Coin toss tie-breaker
        }
        return playerScore > enemyScore;
    }

    void calculateAndApplyDamage(bagel::Entity attacker, bagel::Entity defender, int moveEntityId) {
        bagel::Entity moveEntity = bagel::Entity(bagel::ent_type{moveEntityId});
        if (!moveEntity.has<MoveStats>()) return;

        auto& moveData       = moveEntity.get<PokemonGame::MoveStats>();
        auto& attackerStats  = attacker.get<StatsComponent>();
        auto& defenderStats  = defender.get<StatsComponent>();
        auto& defenderHealth = defender.get<HealthComponent>();

        // Damage Formula: (Attacker Attack + Move Power) - Defender Defense
        int damageDealt = (attackerStats.attack + moveData.power) - defenderStats.defense;
        if (damageDealt < 1) damageDealt = 1; // Ensure at least 1 damage is dealt

        defenderHealth.hp -= damageDealt;
        if (defenderHealth.hp < 0) defenderHealth.hp = 0;
    }

    // --- New Architectural Pure ECS Logic Systems ---

    void inputSystem(const SDL_Event& ev) {
        bagel::Entity bmEnt{{-1}};
        for (auto e = bagel::Entity::first(); !e.eof(); e.next()) {
            if (e.has<BattleManagerComponent>()) { bmEnt = e; break; }
        }
        if (bmEnt.eof()) return;

        auto& bm = bmEnt.get<BattleManagerComponent>();

        if (bm.currentState == ATTACK_SELECT && ev.type == SDL_EVENT_KEY_DOWN) {
            if (ev.key.key == SDLK_LEFT || ev.key.key == SDLK_A) {
                bm.currentAttack = ATTACK_TACKLE;
            } else if (ev.key.key == SDLK_RIGHT || ev.key.key == SDLK_D) {
                bm.currentAttack = ATTACK_EMBER;
            } else if (ev.key.key == SDLK_RETURN) {
                bagel::Entity playerEnt{{-1}}, enemyEnt{{-1}};
                for (auto e = bagel::Entity::first(); !e.eof(); e.next()) {
                    if (e.has<PlayerTag>()) playerEnt = e;
                    if (e.has<EnemyTag>()) enemyEnt = e;
                }

                auto& moves = playerEnt.get<MovesetComponent>();
                int slotIdx = (bm.currentAttack == ATTACK_TACKLE) ? 0 : 1;

                if (moves.pp_current[slotIdx] > 0) {
                    moves.pp_current[slotIdx]--;

                    bool playerGoesFirst = determineIfPlayerGoesFirst(playerEnt, enemyEnt);

                    if (playerGoesFirst) {
                        bm.activeMoveId = moves.move_ids[slotIdx];
                        bagel::Entity moveEnt(ent_type{bm.activeMoveId});
                        std::string msg = std::string("CHARMANDER USES ") + moveEnt.get<MoveStats>().name;
                        std::strncpy(bm.messageText, msg.c_str(), sizeof(bm.messageText) - 1);
                        bm.currentState = MESSAGE_PLAYER_ATTACK;
                        bm.enemyTurnPending = true;
                        bm.playerTurnPending = false;
                    } else {
                        bm.activeMoveId = AiEnemy(enemyEnt, playerEnt);
                        bagel::Entity moveEnt(ent_type{bm.activeMoveId});
                        std::string msg = std::string("CATERPIE USES ") + moveEnt.get<MoveStats>().name;
                        std::strncpy(bm.messageText, msg.c_str(), sizeof(bm.messageText) - 1);
                        bm.currentState = MESSAGE_ENEMY_ATTACK;
                        bm.playerTurnPending = true;
                        bm.enemyTurnPending = false;
                    }
                    bm.stateTimer = 0.0f;
                }
            }
        }
    }

    static void CheckPoisonTicksLocal(bagel::Entity enemyEnt, bagel::Entity playerEnt, BattleManagerComponent& bm) {
        if (!bm.enemyPoisonChecked && enemyEnt.has<PoisonTag>()) {
            bm.enemyPoisonChecked = true;
            bm.poisonTickTargetIsEnemy = true;
            std::strncpy(bm.messageText, "CATERPIE IS POISONED", sizeof(bm.messageText) - 1);
            bm.currentState = POISON_TURN_TEXT;
            bm.stateTimer = 0.0f;
        } else if (!bm.playerPoisonChecked && playerEnt.has<PoisonTag>()) {
            bm.playerPoisonChecked = true;
            bm.poisonTickTargetIsEnemy = false;
            std::strncpy(bm.messageText, "CHARMANDER IS POISONED", sizeof(bm.messageText) - 1);
            bm.currentState = POISON_TURN_TEXT;
            bm.stateTimer = 0.0f;
        } else {
            bm.enemyPoisonChecked = false;
            bm.playerPoisonChecked = false;
            bm.currentState = ATTACK_SELECT;
            bm.stateTimer = 0.0f;
        }
    }

    void battleLogicSystem(float dt) {
        bagel::Entity bmEnt{{-1}}, playerEnt{{-1}}, enemyEnt{{-1}};
        for (auto e = bagel::Entity::first(); !e.eof(); e.next()) {
            if (e.has<BattleManagerComponent>()) bmEnt = e;
            if (e.has<PlayerTag>()) playerEnt = e;
            if (e.has<EnemyTag>()) enemyEnt = e;
        }
        if (bmEnt.eof() || playerEnt.eof() || enemyEnt.eof()) return;

        auto& bm = bmEnt.get<BattleManagerComponent>();
        auto& pVis = playerEnt.get<CombatVisualComponent>();
        auto& eVis = enemyEnt.get<CombatVisualComponent>();

        bm.stateTimer += dt;

        switch (bm.currentState) {
            case ATTACK_SELECT:
                bm.idleTimer += dt * 3.125f; // Sync standard float logic perfectly
                break;

            case START_IDLE:
                bm.idleTimer += dt * 3.125f;
                if (bm.stateTimer >= 0.5f) {
                    bagel::Entity moveEnt(ent_type{bm.activeMoveId});
                    int moveType = moveEnt.get<MoveStats>().type;

                    if (moveType == 0) bm.currentState = TACKLE_MOVE;
                    else if (moveType == 1) bm.currentState = EMBER_MOVE;
                    else if (moveType == 2) bm.currentState = POISON_POWDER_MOVE;

                    bm.stateTimer = 0.0f;
                }
                break;

            case TACKLE_MOVE: {
                if (bm.enemyTurnPending) {
                    float predictedX = pVis.baseDst.x + (bm.stateTimer * 1200.0f);
                    if (predictedX > 380.0f) {
                        calculateAndApplyDamage(playerEnt, enemyEnt, bm.activeMoveId);

                        eVis.startHP = eVis.currentHP;
                        eVis.targetHP = static_cast<float>(enemyEnt.get<HealthComponent>().hp) / enemyEnt.get<HealthComponent>().max_hp;
                        pVis.startHP = pVis.currentHP;
                        pVis.targetHP = static_cast<float>(playerEnt.get<HealthComponent>().hp) / playerEnt.get<HealthComponent>().max_hp;

                        bm.currentState = ENEMY_HIT;
                        bm.stateTimer = 0.0f;
                    }
                } else {
                    float predictedX = eVis.baseDst.x - (bm.stateTimer * 1200.0f);
                    if (predictedX < 171.0f) {
                        calculateAndApplyDamage(enemyEnt, playerEnt, bm.activeMoveId);

                        eVis.startHP = eVis.currentHP;
                        eVis.targetHP = static_cast<float>(enemyEnt.get<HealthComponent>().hp) / enemyEnt.get<HealthComponent>().max_hp;
                        pVis.startHP = pVis.currentHP;
                        pVis.targetHP = static_cast<float>(playerEnt.get<HealthComponent>().hp) / playerEnt.get<HealthComponent>().max_hp;

                        bm.currentState = PLAYER_HIT;
                        bm.stateTimer = 0.0f;
                    }
                }
                break;
            }

            case EMBER_MOVE:
                if (bm.stateTimer >= 1.0f) {
                    if (bm.enemyTurnPending) {
                        calculateAndApplyDamage(playerEnt, enemyEnt, bm.activeMoveId);
                    } else {
                        calculateAndApplyDamage(enemyEnt, playerEnt, bm.activeMoveId);
                    }

                    eVis.startHP = eVis.currentHP;
                    eVis.targetHP = static_cast<float>(enemyEnt.get<HealthComponent>().hp) / enemyEnt.get<HealthComponent>().max_hp;
                    pVis.startHP = pVis.currentHP;
                    pVis.targetHP = static_cast<float>(playerEnt.get<HealthComponent>().hp) / playerEnt.get<HealthComponent>().max_hp;

                    bm.currentState = bm.enemyTurnPending ? ENEMY_HIT : PLAYER_HIT;
                    bm.stateTimer = 0.0f;
                }
                break;

            case POISON_POWDER_MOVE:
                if (bm.stateTimer >= 3.0f) {
                    eVis.startHP = eVis.currentHP;
                    eVis.targetHP = static_cast<float>(enemyEnt.get<HealthComponent>().hp) / enemyEnt.get<HealthComponent>().max_hp;
                    pVis.startHP = pVis.currentHP;
                    pVis.targetHP = static_cast<float>(playerEnt.get<HealthComponent>().hp) / playerEnt.get<HealthComponent>().max_hp;

                    bm.currentState = bm.enemyTurnPending ? ENEMY_HIT : PLAYER_HIT;
                    bm.stateTimer = 0.0f;
                }
                break;

            case ENEMY_HIT:
                if (bm.stateTimer > 0.6f) {
                    if (eVis.targetHP <= 0.0f) {
                        bm.currentState = FINAL_IDLE;
                    } else {
                        bagel::Entity moveEnt(ent_type{bm.activeMoveId});
                        int moveType = moveEnt.get<MoveStats>().type;
                        if (moveType == 2) {
                            std::strncpy(bm.messageText, "CATERPIE IS POISONED", sizeof(bm.messageText) - 1);
                            bm.poisonTargetIsEnemy = true;
                            bm.currentState = MESSAGE_POISONED;
                        } else if (bm.enemyTurnPending) {
                            bm.enemyTurnPending = false;
                            bm.activeMoveId = AiEnemy(enemyEnt, playerEnt);
                            bagel::Entity mEnt(ent_type{bm.activeMoveId});
                            std::string msg = std::string("CATERPIE USES ") + mEnt.get<MoveStats>().name;
                            std::strncpy(bm.messageText, msg.c_str(), sizeof(bm.messageText) - 1);
                            bm.currentState = MESSAGE_ENEMY_ATTACK;
                        } else {
                            bm.enemyPoisonChecked = false;
                            bm.playerPoisonChecked = false;
                            CustomCheckTicks:
                            PokemonGame::CheckPoisonTicksLocal(enemyEnt, playerEnt, bm);
                        }
                    }
                    bm.stateTimer = 0.0f;
                }
                break;

            case MESSAGE_PLAYER_ATTACK:
            case MESSAGE_ENEMY_ATTACK:
                if (bm.stateTimer >= 1.0f) {
                    bagel::Entity moveEnt(ent_type{bm.activeMoveId});
                    int moveType = moveEnt.get<MoveStats>().type;

                    if (moveType == 0) bm.currentState = TACKLE_MOVE;
                    else if (moveType == 1) bm.currentState = EMBER_MOVE;
                    else if (moveType == 2) bm.currentState = POISON_POWDER_MOVE;

                    bm.stateTimer = 0.0f;
                    bm.idleTimer = 0.0f;
                }
                break;

            case MESSAGE_POISONED:
                if (bm.stateTimer >= 1.0f) {
                    if (bm.poisonTargetIsEnemy) {
                        if (!enemyEnt.has<PokemonGame::PoisonTag>()) {
                            enemyEnt.add(PokemonGame::PoisonTag{3});
                        }
                    } else {
                        if (!playerEnt.has<PokemonGame::PoisonTag>()) {
                            playerEnt.add(PokemonGame::PoisonTag{3});
                        }
                    }

                    if (bm.enemyTurnPending) {
                        bm.enemyTurnPending = false;
                        bm.activeMoveId = AiEnemy(enemyEnt, playerEnt);
                        bagel::Entity mEnt(ent_type{bm.activeMoveId});
                        std::string msg = std::string("CATERPIE USES ") + mEnt.get<MoveStats>().name;
                        std::strncpy(bm.messageText, msg.c_str(), sizeof(bm.messageText) - 1);
                        bm.currentState = MESSAGE_ENEMY_ATTACK;
                    } else if (bm.playerTurnPending) {
                        bm.playerTurnPending = false;
                        auto& moves = playerEnt.get<MovesetComponent>();
                        int slotIdx = (bm.currentAttack == ATTACK_TACKLE) ? 0 : 1;
                        bm.activeMoveId = moves.move_ids[slotIdx];
                        bagel::Entity mEnt(ent_type{bm.activeMoveId});
                        std::string msg = std::string("CHARMANDER USES ") + mEnt.get<MoveStats>().name;
                        std::strncpy(bm.messageText, msg.c_str(), sizeof(bm.messageText) - 1);
                        bm.currentState = MESSAGE_PLAYER_ATTACK;
                    } else {
                        bm.enemyPoisonChecked = false;
                        bm.playerPoisonChecked = false;
                        PokemonGame::CheckPoisonTicksLocal(enemyEnt, playerEnt, bm);
                    }
                    bm.stateTimer = 0.0f;
                }
                break;

            case POISON_TURN_TEXT:
                if (bm.stateTimer >= 1.0f) {
                    eVis.startHP = eVis.currentHP;
                    pVis.startHP = pVis.currentHP;

                    if (bm.poisonTickTargetIsEnemy) {
                        auto& hc = enemyEnt.get<HealthComponent>();
                        hc.hp -= 10;
                        if (hc.hp < 0) hc.hp = 0;
                        eVis.targetHP = static_cast<float>(hc.hp) / hc.max_hp;
                    } else {
                        auto& hc = playerEnt.get<HealthComponent>();
                        hc.hp -= 10;
                        if (hc.hp < 0) hc.hp = 0;
                        pVis.targetHP = static_cast<float>(hc.hp) / hc.max_hp;
                    }

                    bm.currentState = STATUS_TICK;
                    bm.stateTimer = 0.0f;
                }
                break;

            case PLAYER_HIT:
                if (bm.stateTimer > 0.6f) {
                    if (pVis.targetHP <= 0.0f) {
                        bm.currentState = FINAL_IDLE;
                    } else {
                        bagel::Entity moveEnt(ent_type{bm.activeMoveId});
                        int moveType = moveEnt.get<MoveStats>().type;
                        if (moveType == 2) {
                            std::strncpy(bm.messageText, "CHARMANDER IS POISONED", sizeof(bm.messageText) - 1);
                            bm.poisonTargetIsEnemy = false;
                            bm.currentState = MESSAGE_POISONED;
                        } else if (bm.playerTurnPending) {
                            bm.playerTurnPending = false;
                            auto& moves = playerEnt.get<MovesetComponent>();
                            int slotIdx = (bm.currentAttack == ATTACK_TACKLE) ? 0 : 1;
                            bm.activeMoveId = moves.move_ids[slotIdx];
                            bagel::Entity mEnt(ent_type{bm.activeMoveId});
                            std::string msg = std::string("CHARMANDER USES ") + mEnt.get<MoveStats>().name;
                            std::strncpy(bm.messageText, msg.c_str(), sizeof(bm.messageText) - 1);
                            bm.currentState = MESSAGE_PLAYER_ATTACK;
                        } else {
                            bm.enemyPoisonChecked = false;
                            bm.playerPoisonChecked = false;
                            PokemonGame::CheckPoisonTicksLocal(enemyEnt, playerEnt, bm);
                        }
                    }
                    bm.stateTimer = 0.0f;
                }
                break;

            case FINAL_IDLE:
                if (pVis.targetHP <= 0.0f) {
                    pVis.baseDst.y += 0.3f;
                }
                if (eVis.targetHP <= 0.0f) {
                    if (eVis.yOffset < 335.0f) {
                        eVis.yOffset += 5.0f;
                    }
                }
                break;

            case STATUS_TICK:
                if (bm.stateTimer > 0.6f) {
                    if (pVis.targetHP <= 0.0f || eVis.targetHP <= 0.0f) {
                        bm.currentState = FINAL_IDLE;
                    } else {
                        PokemonGame::CheckPoisonTicksLocal(enemyEnt, playerEnt, bm);
                    }
                    bm.stateTimer = 0.0f;
                }
                break;
        }

        // On state entry: configure animation entities for FX (Ember / Poison Powder)
        if (bm.currentState != bm.previousState) {
            if (bm.previousState == EMBER_MOVE) {
                for (auto e = bagel::Entity::first(); !e.eof(); e.next()) {
                    if (e.has<EmberFxTag>()) e.get<SpriteComponent>().visible = false;
                }
            } else if (bm.previousState == POISON_POWDER_MOVE) {
                for (auto e = bagel::Entity::first(); !e.eof(); e.next()) {
                    if (e.has<PoisonDropTag>()) e.get<SpriteComponent>().visible = false;
                }
            }

            if (bm.currentState == EMBER_MOVE) {
                for (auto e = bagel::Entity::first(); !e.eof(); e.next()) {
                    if (e.has<EmberFxTag>()) {
                        auto& es = e.get<SpriteComponent>();
                        es.dst = enemyEnt.get<SpriteComponent>().dst;
                        es.src = { 86.0f, 270.0f, 30.0f, 30.0f };
                        es.visible = true;
                        auto& ea = e.get<AnimationComponent>();
                        ea.timer = 0.0f;
                        ea.currentFrame = 0;
                        ea.done = false;
                    }
                }
            } else if (bm.currentState == POISON_POWDER_MOVE) {
                const float scale = 2.5f;
                SDL_FRect targetDstRect = bm.enemyTurnPending ? enemyEnt.get<SpriteComponent>().dst : playerEnt.get<SpriteComponent>().dst;
                const float startY = targetDstRect.y - 15.0f;
                const float fallDistance = targetDstRect.h + 30.0f;
                for (auto e = bagel::Entity::first(); !e.eof(); e.next()) {
                    if (e.has<PoisonDropTag>()) {
                        auto& pd = e.get<PoisonDropTag>();
                        auto& ps = e.get<SpriteComponent>();
                        ps.src = { 511.0f, 684.0f, 8.0f, 16.0f };
                        ps.dst.w = 8.0f * scale;
                        ps.dst.h = 16.0f * scale;
                        ps.dst.x = targetDstRect.x + (targetDstRect.w * pd.xOffsetPct) - (ps.dst.w / 2.0f);
                        ps.dst.y = startY;
                        ps.visible = true;
                        auto& pa = e.get<AnimationComponent>();
                        pa.timer = 0.0f;
                        pa.currentFrame = 0;
                        pa.startDelay = pd.delay;
                        pa.dstStartY = startY;
                        pa.dstFallDistance = fallDistance;
                        pa.done = false;
                    }
                }
            }
            bm.previousState = bm.currentState;
        }
    }

    void combatVisualsSystem(float dt) {
        bagel::Entity bmEnt{{-1}};
        for (auto e = bagel::Entity::first(); !e.eof(); e.next()) {
            if (e.has<BattleManagerComponent>()) { bmEnt = e; break; }
        }
        if (bmEnt.eof()) return;
        auto& bm = bmEnt.get<BattleManagerComponent>();

        bool playerPulse = (bm.currentState == MESSAGE_POISONED && !bm.poisonTargetIsEnemy) ||
                          (bm.currentState == STATUS_TICK && !bm.poisonTickTargetIsEnemy);
        bool enemyPulse = (bm.currentState == MESSAGE_POISONED && bm.poisonTargetIsEnemy) ||
                        (bm.currentState == STATUS_TICK && bm.poisonTickTargetIsEnemy);

        for (auto e = bagel::Entity::first(); !e.eof(); e.next()) {
            if (!e.has<CombatVisualComponent>() || !e.has<SpriteComponent>()) continue;
            auto& vis = e.get<CombatVisualComponent>();
            auto& spr = e.get<SpriteComponent>();

            // Calculate HP updates
            if (bm.currentState == ENEMY_HIT || bm.currentState == PLAYER_HIT || bm.currentState == STATUS_TICK) {
                PokemonGame::UpdateHP(vis.currentHP, vis.startHP, vis.targetHP, bm.stateTimer, 0.6f);
            }

            spr.dst = vis.baseDst;

            if (e.has<PlayerTag>()) {
                if (bm.currentState == ATTACK_SELECT) spr.dst.y += std::sin(bm.idleTimer) * 4.0f;
                else if (bm.currentState == START_IDLE) spr.dst.y += std::sin(bm.idleTimer) * 20.0f;
                else if (bm.currentState == TACKLE_MOVE && bm.enemyTurnPending) {
                    spr.dst.x += (bm.stateTimer * 1200.0f);
                    spr.dst.y -= (bm.stateTimer * 400.0f);
                }
                else if (bm.currentState == PLAYER_HIT) spr.visible = (int(bm.stateTimer * 100) % 2 == 0);
                else spr.visible = true;

                if (playerPulse) {
                    float pulse = (std::sin(bm.stateTimer * 8.0f) + 1.0f) / 2.0f;
                    spr.g = static_cast<Uint8>(80 + (175 * pulse));
                    spr.r = static_cast<Uint8>(180 + (75 * pulse));
                    spr.b = 255;
                } else {
                    spr.r = 255; spr.g = 255; spr.b = 255;
                }
            }
            else if (e.has<EnemyTag>()) {
                spr.dst.y += vis.yOffset;
                if (bm.currentState == TACKLE_MOVE && !bm.enemyTurnPending) {
                    spr.dst.x -= (bm.stateTimer * 1200.0f);
                    spr.dst.y += (bm.stateTimer * 400.0f);
                }
                else if (bm.currentState == ENEMY_HIT) {
                    spr.visible = (int(bm.stateTimer * 100) % 2 == 0);
                    spr.dst.x += (std::rand() % 10) - 5;
                } else spr.visible = true;

                if (enemyPulse) {
                    float pulse = (std::sin(bm.stateTimer * 8.0f) + 1.0f) / 2.0f;
                    spr.g = static_cast<Uint8>(80 + (175 * pulse));
                    spr.r = static_cast<Uint8>(180 + (75 * pulse));
                    spr.b = 255;
                } else {
                    spr.r = 255; spr.g = 255; spr.b = 255;
                }
            }
        }
    }

    void uiLogicSystem() {
        bagel::Entity bmEnt{{-1}};
        for (auto e = bagel::Entity::first(); !e.eof(); e.next()) {
            if (e.has<BattleManagerComponent>()) { bmEnt = e; break; }
        }
        if (bmEnt.eof() || !bmEnt.has<UIDataComponent>()) return;

        auto& bm = bmEnt.get<BattleManagerComponent>();
        auto& uiData = bmEnt.get<UIDataComponent>();
        bool inSelect = (bm.currentState == ATTACK_SELECT);

        bagel::Entity(ent_type{uiData.msgBoxId}).get<SpriteComponent>().visible = inSelect;
        bagel::Entity(ent_type{uiData.msgBoxAltId}).get<SpriteComponent>().visible = !inSelect;

        auto& dot = bagel::Entity(ent_type{uiData.dotId}).get<SpriteComponent>();
        dot.visible = inSelect;
        if (inSelect) dot.dst.x = (bm.currentAttack == ATTACK_TACKLE) ? 30.0f : 300.0f;

        bagel::Entity(ent_type{uiData.typeNormalId}).get<SpriteComponent>().visible = inSelect && (bm.currentAttack == ATTACK_TACKLE);
        bagel::Entity(ent_type{uiData.typeFireId}).get<SpriteComponent>().visible = inSelect && (bm.currentAttack == ATTACK_EMBER);
    }

    void uiRenderSystem(SDL_Renderer* ren, SDL_Texture* uiTex) {
        if (!uiTex) return;

        bagel::Entity bmEnt{{-1}}, playerEnt{{-1}}, enemyEnt{{-1}};
        for (auto e = bagel::Entity::first(); !e.eof(); e.next()) {
            if (e.has<BattleManagerComponent>()) bmEnt = e;
            if (e.has<PlayerTag>()) playerEnt = e;
            if (e.has<EnemyTag>()) enemyEnt = e;
        }
        if (bmEnt.eof() || playerEnt.eof() || enemyEnt.eof()) return;

        auto& bm = bmEnt.get<BattleManagerComponent>();
        auto& pVis = playerEnt.get<CombatVisualComponent>();
        auto& eVis = enemyEnt.get<CombatVisualComponent>();

        SDL_FRect hpBarGreenSrc = { 117.0f, 9.0f, 9.0f, 3.0f };
        SDL_FRect hpBarBlackSrc = { 117.0f, 21.0f, 9.0f, 3.0f };

        // enemy HP bar
        SDL_FRect enemyhpBarDst = { 149.0f, 89.0f, 134.0f, 12.0f};
        SDL_FRect enemyhpBlackBarDst = { 145.0f, 89.0f, 143.0f, 12.0f };
        SDL_RenderTexture(ren, uiTex, &hpBarBlackSrc, &enemyhpBlackBarDst);
        if (eVis.currentHP > 0.0f) {
            SDL_FRect enemyhpGreenDst = enemyhpBarDst;
            enemyhpGreenDst.w *= eVis.currentHP;
            SDL_RenderTexture(ren, uiTex, &hpBarGreenSrc, &enemyhpGreenDst);
        }

        // player HP bar
        SDL_FRect playerHpBarDst = { 599.6f, 347.0f, 137.0f, 12.0f };
        SDL_FRect playerHpBlackBarDst = { 597.0f, 347.0f, 144.0f, 12.0f };
        SDL_RenderTexture(ren, uiTex, &hpBarBlackSrc, &playerHpBlackBarDst);
        if (pVis.currentHP > 0.0f) {
            SDL_FRect playerHpGreenDst = playerHpBarDst;
            playerHpGreenDst.w *= pVis.currentHP;
            SDL_RenderTexture(ren, uiTex, &hpBarGreenSrc, &playerHpGreenDst);
        }

        RenderText(ren, uiTex, "4", 268.0f, 53.0f, 2.3f);
        RenderText(ren, uiTex, "6", 721.0f, 315.0f, 2.3f);

        if (bm.currentState == ATTACK_SELECT) {
            auto& moves = playerEnt.get<MovesetComponent>();
            int slotIdx = (bm.currentAttack == ATTACK_TACKLE) ? 0 : 1;

            bagel::Entity moveEnt(bagel::ent_type{moves.move_ids[slotIdx]});
            auto& moveStats = moveEnt.get<PokemonGame::MoveStats>();

            RenderText(ren, uiTex, std::to_string(moves.pp_current[slotIdx]), 600.0f, 470.0f, 3.0f);
            RenderText(ren, uiTex, std::to_string(moveStats.max_pp), 720.0f, 470.0f, 3.0f);

            RenderText(ren, uiTex, "TACKLE", 50.0f, 470.0f, 3.0f);
            RenderText(ren, uiTex, "EMBER", 320.0f, 470.0f, 3.0f);
        } else if (bm.currentState == MESSAGE_PLAYER_ATTACK || bm.currentState == MESSAGE_ENEMY_ATTACK || bm.currentState == MESSAGE_POISONED || bm.currentState == POISON_TURN_TEXT || bm.currentState == STATUS_TICK) {
            RenderText(ren, uiTex, std::string(bm.messageText), 50.0f, 470.0f, 3.0f);
        }
    }

    // --- Visual Systems ---

    void renderSpriteSystem(SDL_Renderer* ren) {
        std::vector<bagel::Entity> sprites;
        for (auto e = bagel::Entity::first(); !e.eof(); e.next()) {
            if (e.has<SpriteComponent>()) sprites.push_back(e);
        }
        std::stable_sort(sprites.begin(), sprites.end(),
            [](bagel::Entity a, bagel::Entity b) {
                return a.get<SpriteComponent>().z < b.get<SpriteComponent>().z;
            });
        for (auto& e : sprites) {
            auto& sc = e.get<SpriteComponent>();
            if (!sc.visible || sc.tex == nullptr) continue;

            SDL_SetTextureColorMod(sc.tex, sc.r, sc.g, sc.b);
            SDL_RenderTexture(ren, sc.tex, &sc.src, &sc.dst);
            SDL_SetTextureColorMod(sc.tex, 255, 255, 255);
        }
    }

    void animationSystem(float dt) {
        for (auto e = bagel::Entity::first(); !e.eof(); e.next()) {
            if (!e.has<AnimationComponent>() || !e.has<SpriteComponent>()) continue;
            auto& anim = e.get<AnimationComponent>();
            auto& sprite = e.get<SpriteComponent>();
            if (anim.done || !sprite.visible) continue;

            anim.timer += dt;
            if (anim.timer < anim.startDelay) continue;

            float elapsed = anim.timer - anim.startDelay;
            float totalDuration = anim.frameTime * anim.totalFrames;

            // Frame stepping
            int newFrame = static_cast<int>(elapsed / anim.frameTime);
            if (newFrame >= anim.totalFrames) {
                if (anim.loop) {
                    newFrame = newFrame % anim.totalFrames;
                } else {
                    newFrame = anim.totalFrames - 1;
                    anim.done = true;
                    sprite.visible = false;
                }
            }
            anim.currentFrame = newFrame;
            sprite.src.y = anim.srcStartY + newFrame * anim.srcStepY;

            // poison powder falling drops logic
            if (anim.dstFallDistance != 0.0f) {
                float progress = elapsed / totalDuration;
                if (progress > 1.0f) progress = 1.0f;
                sprite.dst.y = anim.dstStartY + anim.dstFallDistance * progress;
            }
        }
    }

    void statusIconSystem() {
        for (auto e = bagel::Entity::first(); !e.eof(); e.next()) {
            if (!e.has<StatusIconComponent>() || !e.has<SpriteComponent>()) continue;
            auto& icon = e.get<StatusIconComponent>();
            auto& sprite = e.get<SpriteComponent>();
            bagel::Entity owner(ent_type{icon.ownerId});
            sprite.visible = owner.has<PoisonTag>();
        }
    }
}
