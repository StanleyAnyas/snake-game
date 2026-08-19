#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <conio.h>
#include <windows.h>
#include <stdbool.h>


#define BOARD_WIDTH            40
#define BOARD_HEIGHT           20
#define MAX_SNAKE_LENGTH       (BOARD_WIDTH * BOARD_HEIGHT)

#define STARTING_LIFE          3
#define INITIAL_VELOCITY_MS    220
#define MIN_VELOCITY_MS        90
#define VELOCITY_STEP          5
#define PAUSE_SLEEP_MS         150

#define SPEED_UP_EVERY_N_FOODS 3
#define SPECIAL_FOOD_EVERY_N   3
#define LIFE_FOOD_EVERY_N      5

#define SPECIAL_FOOD_LIFETIME_MS  9000
#define LIFE_FOOD_LIFETIME_MS    10000

#define SPECIAL_FOOD_POINTS    5
#define SPECIAL_FOOD_GROWTH    2

#define COLOR_DEFAULT          7
#define COLOR_ACCENT           6
#define COLOR_ALERT            12

typedef enum {
    DIR_UP,
    DIR_DOWN,
    DIR_LEFT,
    DIR_RIGHT
} Direction;

typedef struct {
    int x;
    int y;
} Position;

typedef struct {
    Position head;
    Position segments[MAX_SNAKE_LENGTH];
    int length;
    Direction direction;
} Snake;

typedef struct {
    Position pos;
    bool active;
    DWORD spawn_time;
} BonusFood;

typedef struct {
    Snake snake;
    Position food;
    BonusFood special_food;
    BonusFood life_food;

    int life;
    int points;
    int velocity;

    bool game_over;
    bool paused;

    int color_num;
    int prev_color_num;

    int total_food_eaten;
    int foods_since_speedup;
    double distance;
} Game;

/* ============================== Prototypes ============================== */

static void game_init(Game *game);
static void game_loop(Game *game);
static void handle_input(Game *game);
static void update(Game *game);
static void draw(const Game *game);

static void move_snake(Game *game);
static void eat_regular_food(Game *game);
static void eat_special_food(Game *game);
static void eat_life_food(Game *game);
static void check_wall_collision(Game *game);
static void check_self_collision(Game *game);
static void update_bonus_food(Game *game);
static void update_velocity(Game *game);
static void handle_hit(Game *game);
static void reset_snake(Game *game);

static void place_food(Game *game);
static void spawn_special_food(Game *game);
static void spawn_life_food(Game *game);
static bool should_spawn_special(int total_food);
static bool should_spawn_life(int total_food);
static bool is_bonus_timed_out(const BonusFood *bonus, DWORD lifetime_ms);
static void refresh_color(Game *game);

static int find_body_segment(const Game *game, Position cell);
static bool position_equals(Position a, Position b);
static Position random_position(void);
static void set_color(int color);

/* ============================== Main ============================== */

int main(void) {
    SetConsoleOutputCP(CP_UTF8);
    srand((unsigned)time(NULL));

    Game game;
    game_init(&game);
    game_loop(&game);
    return 0;
}

static void game_init(Game *game) {
    game->snake.head = (Position){ BOARD_WIDTH / 2, BOARD_HEIGHT / 2 };
    game->snake.segments[0] = game->snake.head;
    game->snake.length = 1;
    game->snake.direction = DIR_UP;

    game->life = STARTING_LIFE;
    game->points = 0;
    game->velocity = INITIAL_VELOCITY_MS;

    game->game_over = false;
    game->paused = false;

    game->color_num = COLOR_DEFAULT;
    game->prev_color_num = COLOR_DEFAULT;

    game->total_food_eaten = 0;
    game->foods_since_speedup = 0;
    game->distance = 0.0;

    game->special_food.active = false;
    game->life_food.active = false;

    place_food(game);
}

static void game_loop(Game *game) {
    while (!game->game_over) {
        system("cls");
        handle_input(game);

        if (!game->paused) {
            update(game);
        }

        draw(game);
        Sleep(game->paused ? PAUSE_SLEEP_MS : game->velocity);
    }
}

static void handle_input(Game *game) {
    if (!kbhit()) {
        return;
    }

    char key = getch();

    if (key == 'p' || key == 'P') {
        game->paused = !game->paused;
        return;
    }

    if (game->paused) {
        return;
    }

    switch (key) {
        case 'w': case 'W': game->snake.direction = DIR_UP;    break;
        case 's': case 'S': game->snake.direction = DIR_DOWN;  break;
        case 'a': case 'A': game->snake.direction = DIR_LEFT;  break;
        case 'd': case 'D': game->snake.direction = DIR_RIGHT; break;
        default: break;
    }
}

static void update(Game *game) {
    game->distance += 1.0;
    refresh_color(game);
    update_bonus_food(game);

    move_snake(game);
    check_wall_collision(game);
    check_self_collision(game);

    update_velocity(game);
}

static void move_snake(Game *game) {
    Snake *snake = &game->snake;

    /* Shift each segment back one position. */
    for (int i = snake->length - 1; i > 0; i--) {
        snake->segments[i] = snake->segments[i - 1];
    }

    /* Move the head according to the current direction. */
    switch (snake->direction) {
        case DIR_UP:    snake->head.y--; break;
        case DIR_DOWN:  snake->head.y++; break;
        case DIR_LEFT:  snake->head.x--; break;
        case DIR_RIGHT: snake->head.x++; break;
    }
    snake->segments[0] = snake->head;

    /* Resolve what, if anything, the head landed on. */
    if (position_equals(snake->head, game->food)) {
        eat_regular_food(game);
    } else if (game->special_food.active &&
               position_equals(snake->head, game->special_food.pos)) {
        eat_special_food(game);
    } else if (game->life_food.active &&
               position_equals(snake->head, game->life_food.pos)) {
        eat_life_food(game);
    }
}

static void eat_regular_food(Game *game) {
    Beep(300, 50);
    game->snake.length++;
    game->points++;
    game->total_food_eaten++;
    game->foods_since_speedup++;

    place_food(game);

    if (should_spawn_special(game->total_food_eaten)) {
        spawn_special_food(game);
    }
    if (should_spawn_life(game->total_food_eaten)) {
        spawn_life_food(game);
    }
}

static void eat_special_food(Game *game) {
    Beep(600, 50);
    game->points += SPECIAL_FOOD_POINTS;
    game->snake.length += SPECIAL_FOOD_GROWTH;
    game->special_food.active = false;
}

static void eat_life_food(Game *game) {
    Beep(700, 50);
    game->life++;
    game->life_food.active = false;
}

static void check_wall_collision(Game *game) {
    Position head = game->snake.head;
    if (head.x <= 0 || head.x >= BOARD_WIDTH - 1 ||
        head.y <= 0 || head.y >= BOARD_HEIGHT - 1) {
        handle_hit(game);
    }
}

static void check_self_collision(Game *game) {
    for (int i = 1; i < game->snake.length; i++) {
        if (position_equals(game->snake.head, game->snake.segments[i])) {
            handle_hit(game);
            break;
        }
    }
}

static void handle_hit(Game *game) {
    if (game->life <= 0) {
        game->game_over = true;
        return;
    }
    reset_snake(game);
    game->life--;
}

static void reset_snake(Game *game) {
    game->snake.head = (Position){ BOARD_WIDTH / 2, BOARD_HEIGHT / 2 };
    game->snake.segments[0] = game->snake.head;
}

static void update_bonus_food(Game *game) {
    if (game->special_food.active &&
        is_bonus_timed_out(&game->special_food, SPECIAL_FOOD_LIFETIME_MS)) {
        game->special_food.active = false;
    }
    if (game->life_food.active &&
        is_bonus_timed_out(&game->life_food, LIFE_FOOD_LIFETIME_MS)) {
        game->life_food.active = false;
    }
}

static void update_velocity(Game *game) {
    if (game->foods_since_speedup >= SPEED_UP_EVERY_N_FOODS &&
        game->velocity > MIN_VELOCITY_MS) {
        game->velocity -= VELOCITY_STEP;
        game->foods_since_speedup = 0;
    }
}

/* ============================== Food placement ============================== */

static void place_food(Game *game) {
    game->food = random_position();
}

static void spawn_special_food(Game *game) {
    do {
        game->special_food.pos = random_position();
    } while (position_equals(game->special_food.pos, game->food));

    game->special_food.active = true;
    game->special_food.spawn_time = GetTickCount();
}

static void spawn_life_food(Game *game) {
    do {
        game->life_food.pos = random_position();
    } while (position_equals(game->life_food.pos, game->food));

    game->life_food.active = true;
    game->life_food.spawn_time = GetTickCount();
}

static bool should_spawn_special(int total_food) {
    return total_food % SPECIAL_FOOD_EVERY_N == 0;
}

static bool should_spawn_life(int total_food) {
    return total_food % LIFE_FOOD_EVERY_N == 0;
}

static bool is_bonus_timed_out(const BonusFood *bonus, DWORD lifetime_ms) {
    return (GetTickCount() - bonus->spawn_time) >= lifetime_ms;
}

/* ============================== Rendering ============================== */

static void draw(const Game *game) {
    for (int y = 0; y < BOARD_HEIGHT; y++) {
        for (int x = 0; x < BOARD_WIDTH; x++) {
            Position cell = { x, y };

            if (y == 0 || y == BOARD_HEIGHT - 1 ||
                x == 0 || x == BOARD_WIDTH - 1) {
                printf("#");
            } else if (position_equals(cell, game->food)) {
                printf("🍎");
            } else if (game->special_food.active &&
                    position_equals(cell, game->special_food.pos)) {
                printf("💎");
            } else if (game->life_food.active &&
                    position_equals(cell, game->life_food.pos)) {
                printf("❤️");
            } else {
                int segment = find_body_segment(game, cell);
                if (segment == 0) {
                    printf("@");
                } else if (segment > 0) {
                    set_color(game->color_num);
                    printf("o");
                    set_color(COLOR_DEFAULT);
                } else {
                    printf(" ");
                }
            }
        }
        printf("\n");
    }

    set_color(COLOR_ACCENT);
    printf("Points: %d\n", game->points);

    if (game->paused) {
        set_color(COLOR_ALERT);
        printf("\n GAME PAUSED");
    } else {
        printf("distance: %.2f km\n", (game->distance * 10) / 1000.0);
        printf("LIFE %d", game->life);
    }
    set_color(COLOR_DEFAULT);
}

static int find_body_segment(const Game *game, Position cell) {
    for (int i = 0; i < game->snake.length; i++) {
        if (position_equals(game->snake.segments[i], cell)) {
            return i;
        }
    }
    return -1;
}

/* ============================== Helpers ============================== */

static void refresh_color(Game *game) {
    static const int palette[] = { 1, 3, 4, 5, 14, COLOR_DEFAULT };
    const int palette_size = (int)(sizeof(palette) / sizeof(palette[0]));

    int next;
    do {
        next = palette[rand() % palette_size];
    } while (next == game->prev_color_num);

    game->color_num = next;
    game->prev_color_num = next;
}

static bool position_equals(Position a, Position b) {
    return a.x == b.x && a.y == b.y;
}

static Position random_position(void) {
    Position pos;
    pos.x = rand() % (BOARD_WIDTH - 2) + 1;
    pos.y = rand() % (BOARD_HEIGHT - 2) + 1;
    return pos;
}

static void set_color(int color) {
    SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), color);
}