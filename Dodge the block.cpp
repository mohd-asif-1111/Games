#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_mixer.h>
#include <SDL2/SDL_ttf.h>

#include <iostream>
#include <stdlib.h>
#include <ctime>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath> // For std::round

// Screen settings
int screenWidth = 800;
int screenHeight = 600;
const char* windowTitle = "Dodge the Blocks";

// Player settings
int playerWidth = 100;
int playerHeight = 100;

typedef struct {
    SDL_Rect size;
    float speed;
} Player;

// New Enemy types
enum class EnemyType { NORMAL, FAST, SLOW_LARGE };

typedef struct {
    SDL_Rect size;
    float speed;
    EnemyType type; // To distinguish enemy behavior/appearance
} Enemy;

// New Pickup types
enum class PickupType { LIFE, SCORE_MULTIPLIER, SLOW_TIME };

typedef struct {
    SDL_Rect size;
    float speed;
    PickupType type; // To distinguish pickup effects/appearance
} Pickup;

std::vector<Enemy> enemies;
std::vector<Pickup> pickups;

SDL_Window* window = nullptr;
SDL_Renderer* renderer = nullptr;

// Game State
enum class GameState { PLAYING, GAME_OVER };
GameState state = GameState::PLAYING;

// Assets
SDL_Texture* player_sprite = nullptr;
SDL_Texture* enemy_sprite = nullptr;        // Normal
SDL_Texture* enemy_fast_sprite = nullptr;   // NEW
SDL_Texture* enemy_large_sprite = nullptr;  // NEW
SDL_Texture* life_texture = nullptr;        // Life pickup
SDL_Texture* multiplier_texture = nullptr;  // NEW
SDL_Texture* slow_time_texture = nullptr;   // NEW
SDL_Texture* background_image = nullptr;
Mix_Music* bgmusic = nullptr;
Mix_Chunk* scoringSound = nullptr;
TTF_Font* font = nullptr;

// Game vars
Player player;
int score = 0;
int lives = 5;
int lastScore = 0;
float cooldown = 0.0f;

// Difficulty and Power-up vars
float difficultyScale = 1.0f; // Multiplier for enemy speed/spawn rate
float time_elapsed = 0.0f;    // To track game time for scaling
int scoreMultiplier = 1;      // For the score multiplier pickup
float timeSlowEffect = 1.0f;  // For the slow time pickup (1.0 = normal, 0.5 = slow)
float timeSlowTimer = 0.0f;   // Tracks how long the slow time effect lasts
const float MAX_TIME_SLOW = 5.0f; // Max duration for slow time effect (seconds)
const float DIFFICULTY_INTERVAL = 30.0f; // Time in seconds to increase difficulty

// Buttons
SDL_Rect restartBtn, quitBtn;

// ---------------- Initialization and Utility ----------------
bool init(){
    if(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) < 0){
        std::cout << "SDL Init Failed: " << SDL_GetError() << std::endl;
        return false;
    }
    // Added 0 check for IMG_Init success
    if((IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG) & (IMG_INIT_PNG | IMG_INIT_JPG)) != (IMG_INIT_PNG | IMG_INIT_JPG)){
        std::cout << "IMG Init Failed: " << IMG_GetError() << std::endl;
        return false;
    }
    if(Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048) < 0){
        std::cout << "Mixer Init Failed: " << Mix_GetError() << std::endl;
        return false;
    }
    if(TTF_Init() == -1){
        std::cout << "TTF Init Failed: " << TTF_GetError() << std::endl;
        return false;
    }

    window = SDL_CreateWindow(windowTitle, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, screenWidth, screenHeight, SDL_WINDOW_SHOWN);
    if(!window){
        std::cout << "Window creation failed: " << SDL_GetError() << std::endl;
        return false;
    }

    SDL_GetWindowSize(window, &screenWidth, &screenHeight);

    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    if(!renderer){
        std::cout << "Renderer creation failed: " << SDL_GetError() << std::endl;
        return false;
    }

    return true;
}

void clean(void){
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    TTF_Quit();
    IMG_Quit();
    Mix_Quit();
    SDL_Quit();
}

bool isCollide(SDL_Rect &a, SDL_Rect &b){
    return (a.x + a.w >= b.x &&
            a.x <= b.x + b.w &&
            a.y + a.h >= b.y &&
            a.y <= b.y + b.h);
}

SDL_Texture* loadTexture(std::string path){
    SDL_Surface* surface = IMG_Load(path.c_str());
    if(!surface){
        std::cout << "IMG Load Failed: " << path << " - " << IMG_GetError() << std::endl;
        return nullptr;
    }
    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_FreeSurface(surface);
    return texture;
}

Mix_Music* loadMusic(std::string path){
    Mix_Music* mus = Mix_LoadMUS(path.c_str());
    if(!mus) std::cout << "Music Load Failed: " << path << " - " << Mix_GetError() << std::endl;
    return mus;
}

Mix_Chunk* loadSound(std::string path){
    Mix_Chunk* chunk = Mix_LoadWAV(path.c_str());
    if(!chunk) std::cout << "Sound Load Failed: " << path << " - " << Mix_GetError() << std::endl;
    return chunk;
}

TTF_Font* loadFont(std::string path, int size){
    TTF_Font* f = TTF_OpenFont(path.c_str(), size);
    if(!f) std::cout << "Font Load Failed: " << path << " - " << TTF_GetError() << std::endl;
    return f;
}

Enemy spawnEnemy(){
    // Randomly select one of the new types based on difficultyScale
    int type_roll = rand() % 100;
    EnemyType type = EnemyType::NORMAL;
    // As difficulty increases, faster/larger enemies are more likely
    if (difficultyScale >= 1.5f && type_roll < 30) {
        type = EnemyType::FAST;
    } else if (difficultyScale >= 2.5f && type_roll < 50) {
        type = EnemyType::SLOW_LARGE;
    }

    int random_size = 0;
    float base_speed = 0.0f;
    float random_speed_boost = 0.0f;

    switch(type){
        case EnemyType::NORMAL:
            random_size = (rand() % 41) + 60; // 60-100
            base_speed = 600.0f;
            random_speed_boost = 200.0f; // Base speed + (0-200)
            break;
        case EnemyType::FAST:
            random_size = (rand() % 31) + 50; // 50-80 (smaller, faster)
            base_speed = 900.0f;
            random_speed_boost = 300.0f; // Base speed + (0-300)
            break;
        case EnemyType::SLOW_LARGE:
            random_size = (rand() % 51) + 120; // 120-170 (large, slow)
            base_speed = 400.0f;
            random_speed_boost = 100.0f; // Base speed + (0-100)
            break;
    }

    Enemy enemy;
    enemy.type = type; // ASSIGN TYPE
    enemy.size.w = enemy.size.h = random_size;
    enemy.size.y = -enemy.size.h;
    
    // Scale speed by difficulty
    enemy.speed = (base_speed + (rand() % (int)random_speed_boost)) * difficultyScale;
    
    // Ensure FAST enemies are fast enough relative to difficulty
    if (type == EnemyType::FAST) enemy.speed = std::max(enemy.speed, 900.0f * difficultyScale);

    enemy.size.x = rand() % (screenWidth - enemy.size.w);
    return enemy;
}

Pickup spawnPickup(){
    int size = 100; // small heart/powerup
    float speed = (rand() % 101) + 300; // slower than enemies

    // Randomly select pickup type
    PickupType type;
    int roll = rand() % 100;
    if (roll < 40) type = PickupType::LIFE; // 40% chance
    else if (roll < 70) type = PickupType::SCORE_MULTIPLIER; // 30% chance
    else type = PickupType::SLOW_TIME; // 30% chance

    Pickup p;
    p.type = type; // ASSIGN TYPE
    p.size.w = p.size.h = size;
    p.size.x = rand() % (screenWidth - p.size.w);
    p.size.y = -p.size.h;
    p.speed = speed;
    return p;
}

// Reset game
void restartGame(){
    score = 0;
    lives = 5;
    lastScore = 0;
    cooldown = 0.0f;
    
    // Reset difficulty/power-up variables
    difficultyScale = 1.0f; 
    time_elapsed = 0.0f;
    scoreMultiplier = 1;
    timeSlowEffect = 1.0f;
    timeSlowTimer = 0.0f;
    
    enemies.clear();
    pickups.clear();
    enemies.push_back(spawnEnemy());
    player = { { screenWidth/2 - playerWidth/2, screenHeight - playerHeight*5, playerWidth, playerHeight }, 600 };
    state = GameState::PLAYING;
}

// ---------------- Main ----------------
int main(int argc, char *argv[]){
    if(!init()) return -1;

    // Load assets (Ensure these paths and names match your files)
    player_sprite = loadTexture("/sdcard/Texture/player_sprite.png");
    enemy_sprite = loadTexture("/sdcard/Texture/enemy_sprite_normal.png");
    enemy_fast_sprite = loadTexture("/sdcard/Texture/enemy_sprite_fast.png");
    enemy_large_sprite = loadTexture("/sdcard/Texture/enemy_sprite_large.png");
    life_texture = loadTexture("/sdcard/Texture/life.png");
    multiplier_texture = loadTexture("/sdcard/Texture/multiplier.png");
    slow_time_texture = loadTexture("/sdcard/Texture/slow_time.png");
    background_image = loadTexture("/sdcard/Texture/background2.jpg");
    bgmusic = loadMusic("/sdcard/Music/background_music.mp3");
    scoringSound = loadSound("/sdcard/Music/scoring_sound.wav");
    font = loadFont("/sdcard/Font/pixel.ttf", 48);

    // Check all essential assets are loaded
    if(!player_sprite || !enemy_sprite || !enemy_fast_sprite || !enemy_large_sprite || !life_texture || !multiplier_texture || !slow_time_texture || !background_image || !bgmusic || !scoringSound || !font)
        return -1;

    // Start music
    if (bgmusic) Mix_PlayMusic(bgmusic, -1);

    srand(time(nullptr));
    restartGame();

    Uint32 lastFrameTime = SDL_GetTicks();
    bool running = true;
    bool finger_down = false;
    float tx = 0;

    while(running){
        Uint32 currentFrameTime = SDL_GetTicks();
        float delta = (currentFrameTime - lastFrameTime) / 1000.0f;
        if(delta > 0.05f) delta = 0.05f;
        lastFrameTime = currentFrameTime;

        // Apply slow-time effect to delta for game updates (but not timers)
        float effective_delta = delta * timeSlowEffect;

        // Update timers
        cooldown += effective_delta;
        time_elapsed += delta; // Use actual delta for game time tracking
        
        if (timeSlowTimer > 0.0f) {
            timeSlowTimer -= delta; // Use actual delta to decrease timer
            if (timeSlowTimer <= 0.0f) {
                timeSlowTimer = 0.0f;
                timeSlowEffect = 1.0f; // Effect ends
            }
        }

        // Difficulty Scaling Check
        if (time_elapsed >= DIFFICULTY_INTERVAL) {
            difficultyScale += 0.2f;
            time_elapsed -= DIFFICULTY_INTERVAL; // Reset interval
        }

        // Events
        SDL_Event event;
        while(SDL_PollEvent(&event)){
            if(event.type == SDL_QUIT) running = false;

            if(state == GameState::PLAYING){
                // Input handling (same as before)
                if(event.type == SDL_FINGERDOWN){ finger_down = true; tx = event.tfinger.x * screenWidth; }
                if(event.type == SDL_FINGERUP){ finger_down = false; }
                if(event.type == SDL_FINGERMOTION){ tx = event.tfinger.x * screenWidth; }
                if(event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT){ finger_down = true; tx = event.button.x; }
                if(event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT){ finger_down = false; }
                if(event.type == SDL_MOUSEMOTION && finger_down){ tx = event.motion.x; }
            }
            else if(state == GameState::GAME_OVER){
                if(event.type == SDL_MOUSEBUTTONDOWN){
                    int mx = event.button.x, my = event.button.y;
                    SDL_Point mousePoint{mx, my};
                    if(SDL_PointInRect(&mousePoint, &restartBtn)){
                        restartGame();
                    } else if(SDL_PointInRect(&mousePoint, &quitBtn)){
                        running = false;
                    }
                }
            }
        }

        if(state == GameState::PLAYING){
            // Update player
            if(finger_down){
                if(tx < (screenWidth / 2)) player.size.x -= player.speed * effective_delta;
                else player.size.x += player.speed * effective_delta;
            }

            // Update enemies and check collisions
            for(int i = 0;i < enemies.size();i++){
                enemies[i].size.y += enemies[i].speed * effective_delta;
                
                if(isCollide(enemies[i].size, player.size)){
                    lives--;
                    // Penalty is greater for faster enemies
                    score -= (enemies[i].type == EnemyType::FAST ? 2 : 1);
                    
                    enemies.erase(enemies.begin() + i);
                    i--;
                } else if(enemies[i].size.y > screenHeight){
                    // Enemy successfully dodged
                    score += (1 * scoreMultiplier);
                    Mix_PlayChannel(-1, scoringSound, 0);
                    enemies.erase(enemies.begin() + i);
                    i--;
                }
            }

            // Update pickups and check collisions
            for(int i = 0;i < pickups.size();i++){
                pickups[i].size.y += pickups[i].speed * effective_delta;
                
                if(isCollide(pickups[i].size, player.size)){
                    switch(pickups[i].type){
                        case PickupType::LIFE:
                            if(lives < 10) lives++;
                            break;
                        case PickupType::SCORE_MULTIPLIER:
                            scoreMultiplier = 2; // Sets multiplier to 2x (could be timed if needed)
                            break;
                        case PickupType::SLOW_TIME:
                            timeSlowEffect = 0.5f; // Halve game speed
                            timeSlowTimer = MAX_TIME_SLOW;
                            break;
                    }
                    pickups.erase(pickups.begin() + i);
                    i--;
                } else if(pickups[i].size.y > screenHeight){
                    pickups.erase(pickups.begin() + i);
                    i--;
                }
            }

            if(lives <= 0) {
                state = GameState::GAME_OVER;
                scoreMultiplier = 1; // Reset powerups on game over
                timeSlowEffect = 1.0f;
                timeSlowTimer = 0.0f;
            }

            // Enemy/Pickup spawning
            float spawn_rate_multiplier = std::clamp(1.0f / difficultyScale, 0.1f, 1.0f); 
            float spawn_cooldown = 0.25f * spawn_rate_multiplier;
            
            while(cooldown >= spawn_cooldown && enemies.size() < 10){
                cooldown -= spawn_cooldown;

                // 5% chance spawn pickup
                if(rand() % 100 < 5) pickups.push_back(spawnPickup());
                else enemies.push_back(spawnEnemy());
            }
            player.size.x = std::clamp(player.size.x, 0, screenWidth - player.size.w);

            // Render game
            SDL_RenderClear(renderer);
            SDL_RenderCopy(renderer, background_image, nullptr, nullptr);
            SDL_RenderCopy(renderer, player_sprite, nullptr, &player.size);
            
            // Render enemies with correct textures
            for(Enemy &e : enemies) {
                SDL_Texture* current_enemy_texture = enemy_sprite;
                switch(e.type){
                    case EnemyType::FAST: current_enemy_texture = enemy_fast_sprite; break;
                    case EnemyType::SLOW_LARGE: current_enemy_texture = enemy_large_sprite; break;
                    default: current_enemy_texture = enemy_sprite; break;
                }
                SDL_RenderCopy(renderer, current_enemy_texture, nullptr, &e.size);
            }

            // Render pickups with correct textures
            for(Pickup &p : pickups) {
                SDL_Texture* current_pickup_texture = life_texture;
                switch(p.type){
                    case PickupType::SCORE_MULTIPLIER: current_pickup_texture = multiplier_texture; break;
                    case PickupType::SLOW_TIME: current_pickup_texture = slow_time_texture; break;
                    default: current_pickup_texture = life_texture; break;
                }
                SDL_RenderCopy(renderer, current_pickup_texture, nullptr, &p.size);
            }


            // Draw score
            std::string scoreStr = "Score: " + std::to_string(score);
            if (scoreMultiplier > 1) scoreStr += " (x" + std::to_string(scoreMultiplier) + ")";
            
            SDL_Surface* surf = TTF_RenderText_Solid(font, scoreStr.c_str(), {255,255,255,255});
            SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer, surf);
            SDL_Rect dst{20,20,surf->w,surf->h};
            SDL_RenderCopy(renderer, tex, nullptr, &dst);
            SDL_FreeSurface(surf);
            SDL_DestroyTexture(tex);
            
            // Draw Slow Time Status
            if (timeSlowTimer > 0.0f) {
                int time_left = (int)std::round(timeSlowTimer);
                std::string slowStr = "SLOW: " + std::to_string(time_left);
                surf = TTF_RenderText_Solid(font, slowStr.c_str(), {100,200,255,255});
                tex = SDL_CreateTextureFromSurface(renderer, surf);
                SDL_Rect slowDst{screenWidth-surf->w-20, 20, surf->w, surf->h};
                SDL_RenderCopy(renderer, tex, nullptr, &slowDst);
                SDL_FreeSurface(surf);
                SDL_DestroyTexture(tex);
            }
            
            // Draw lives
            for(int i=0;i<lives;i++){
                SDL_Rect life_box = { 20 + i*36, dst.y+dst.h+10, 32,32 };
                SDL_RenderCopy(renderer, life_texture, nullptr, &life_box);
            }

            SDL_RenderPresent(renderer);
        }
        else if(state == GameState::GAME_OVER){
            // Game Over rendering (no change)
            SDL_RenderClear(renderer);

            // Dark background
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderFillRect(renderer, nullptr);

            // Game Over text
            SDL_Color red = {255,50,50,255};
            SDL_Surface* surf = TTF_RenderText_Blended(font, "GAME OVER", red);
            SDL_Texture* msg = SDL_CreateTextureFromSurface(renderer, surf);
            SDL_Rect dst{(screenWidth-surf->w)/2, screenHeight/5, surf->w, surf->h};
            SDL_RenderCopy(renderer, msg, nullptr, &dst);
            SDL_FreeSurface(surf); SDL_DestroyTexture(msg);

            // Final score
            std::string finalScore = "Final Score: " + std::to_string(score);
            surf = TTF_RenderText_Blended(font, finalScore.c_str(), {255,255,255,255});
            msg = SDL_CreateTextureFromSurface(renderer, surf);
            dst = {(screenWidth-surf->w)/2, screenHeight/3, surf->w, surf->h};
            SDL_RenderCopy(renderer, msg, nullptr, &dst);
            SDL_FreeSurface(surf); SDL_DestroyTexture(msg);

            // Restart button
            restartBtn = {screenWidth/2 - 100, screenHeight/2, 200, 60};
            quitBtn = {screenWidth/2 - 100, screenHeight/2+80, 200, 60};

            int mx,my; SDL_GetMouseState(&mx,&my);
            SDL_Point mouse{mx,my};

            // Restart hover
            if(SDL_PointInRect(&mouse, &restartBtn)) SDL_SetRenderDrawColor(renderer, 100,200,100,255);
            else SDL_SetRenderDrawColor(renderer, 70,150,70,255);
            SDL_RenderFillRect(renderer, &restartBtn);

            surf = TTF_RenderText_Blended(font, "RESTART", {255,255,255,255});
            msg = SDL_CreateTextureFromSurface(renderer, surf);
            dst = {restartBtn.x + (restartBtn.w-surf->w)/2, restartBtn.y + (restartBtn.h-surf->h)/2, surf->w, surf->h};
            SDL_RenderCopy(renderer, msg, nullptr, &dst);
            SDL_FreeSurface(surf); SDL_DestroyTexture(msg);

            // Quit hover
            if(SDL_PointInRect(&mouse, &quitBtn)) SDL_SetRenderDrawColor(renderer, 200,100,100,255);
            else SDL_SetRenderDrawColor(renderer, 150,70,70,255);
            SDL_RenderFillRect(renderer, &quitBtn);

            surf = TTF_RenderText_Blended(font, "QUIT", {255,255,255,255});
            msg = SDL_CreateTextureFromSurface(renderer, surf);
            dst = {quitBtn.x + (quitBtn.w-surf->w)/2, quitBtn.y + (quitBtn.h-surf->h)/2, surf->w, surf->h};
            SDL_RenderCopy(renderer, msg, nullptr, &dst);
            SDL_FreeSurface(surf); SDL_DestroyTexture(msg);

            SDL_RenderPresent(renderer);
        }

        SDL_Delay(16);
    }

    // Cleanup (Updated with new textures)
    Mix_HaltMusic();
    Mix_FreeChunk(scoringSound);
    Mix_FreeMusic(bgmusic);
    SDL_DestroyTexture(player_sprite);
    SDL_DestroyTexture(enemy_sprite);
    SDL_DestroyTexture(enemy_fast_sprite);
    SDL_DestroyTexture(enemy_large_sprite);
    SDL_DestroyTexture(life_texture);
    SDL_DestroyTexture(multiplier_texture);
    SDL_DestroyTexture(slow_time_texture);
    SDL_DestroyTexture(background_image);
    TTF_CloseFont(font);

    clean();
    return 0;
}
