// ============================================================================
//  ASCII Roguelike Dungeon Crawler
//  Pure standard-library C++ (C++11). No external dependencies.
//
//  Build:  g++ -std=c++11 roguelike.cpp -o roguelike
//  Run:    ./roguelike      (Linux/macOS)
//          roguelike.exe    (Windows)
//
//  Goal: descend through procedurally generated dungeon levels, fight
//        monsters, collect gold and potions, and survive as deep as you can.
// ============================================================================

#include <iostream>
#include <vector>
#include <string>
#include <cstdlib>
#include <ctime>
#include <cmath>

// ----- Terminal helpers ----------------------------------------------------

void clearScreen() {
    // ANSI escape: works in modern Windows Terminal, macOS, and Linux.
    std::cout << "\033[2J\033[H";
}

// ----- Map tiles -----------------------------------------------------------

const char WALL   = '#';
const char FLOOR  = '.';
const char PLAYER = '@';
const char STAIRS = '>';
const char GOLD   = '$';
const char POTION = '!';

const int MAP_W = 60;
const int MAP_H = 20;

// ----- Entities ------------------------------------------------------------

struct Monster {
    int x, y;
    int hp;
    int attack;
    char glyph;
    bool alive;
    std::string name;
};

struct Player {
    int x, y;
    int hp;
    int maxHp;
    int attack;
    int gold;
    int potions;
    int level; // dungeon depth
};

// ----- Rectangular room ----------------------------------------------------

struct Room {
    int x, y, w, h;
    int centerX() const { return x + w / 2; }
    int centerY() const { return y + h / 2; }
    bool intersects(const Room& o) const {
        return x <= o.x + o.w && x + w >= o.x &&
               y <= o.y + o.h && y + h >= o.y;
    }
};

// ----- Random helper -------------------------------------------------------

int randRange(int lo, int hi) { // inclusive
    return lo + std::rand() % (hi - lo + 1);
}

// ----- Dungeon -------------------------------------------------------------

struct Dungeon {
    std::vector<std::string> map;
    std::vector<Monster> monsters;
    int stairsX, stairsY;

    char tileAt(int x, int y) const {
        if (y < 0 || y >= MAP_H || x < 0 || x >= MAP_W) return WALL;
        return map[y][x];
    }
    void setTile(int x, int y, char c) {
        if (y < 0 || y >= MAP_H || x < 0 || x >= MAP_W) return;
        map[y][x] = c;
    }
};

void carveRoom(Dungeon& d, const Room& r) {
    for (int yy = r.y; yy < r.y + r.h; ++yy)
        for (int xx = r.x; xx < r.x + r.w; ++xx)
            d.setTile(xx, yy, FLOOR);
}

void carveHTunnel(Dungeon& d, int x1, int x2, int y) {
    for (int x = std::min(x1, x2); x <= std::max(x1, x2); ++x)
        d.setTile(x, y, FLOOR);
}

void carveVTunnel(Dungeon& d, int y1, int y2, int x) {
    for (int y = std::min(y1, y2); y <= std::max(y1, y2); ++y)
        d.setTile(x, y, FLOOR);
}

// Generates a fresh dungeon level. Returns the player's starting position
// via startX/startY (the center of the first room).
Dungeon generateDungeon(int depth, int& startX, int& startY) {
    Dungeon d;
    d.map.assign(MAP_H, std::string(MAP_W, WALL));

    std::vector<Room> rooms;
    int maxRooms = 10;
    for (int i = 0; i < maxRooms; ++i) {
        int w = randRange(4, 9);
        int h = randRange(3, 6);
        int x = randRange(1, MAP_W - w - 1);
        int y = randRange(1, MAP_H - h - 1);
        Room r{ x, y, w, h };

        bool overlaps = false;
        for (const auto& other : rooms)
            if (r.intersects(other)) { overlaps = true; break; }
        if (overlaps) continue;

        carveRoom(d, r);

        if (!rooms.empty()) {
            // Connect to the previous room with an L-shaped corridor.
            int prevX = rooms.back().centerX();
            int prevY = rooms.back().centerY();
            int curX = r.centerX();
            int curY = r.centerY();
            if (std::rand() % 2 == 0) {
                carveHTunnel(d, prevX, curX, prevY);
                carveVTunnel(d, prevY, curY, curX);
            } else {
                carveVTunnel(d, prevY, curY, prevX);
                carveHTunnel(d, prevX, curX, curY);
            }
        }
        rooms.push_back(r);
    }

    // Player starts in the first room.
    startX = rooms.front().centerX();
    startY = rooms.front().centerY();

    // Stairs go in the last room.
    d.stairsX = rooms.back().centerX();
    d.stairsY = rooms.back().centerY();
    d.setTile(d.stairsX, d.stairsY, STAIRS);

    // Scatter gold and potions on random floor tiles.
    int items = randRange(3, 6);
    for (int i = 0; i < items; ++i) {
        int rx = randRange(1, MAP_W - 2);
        int ry = randRange(1, MAP_H - 2);
        if (d.tileAt(rx, ry) == FLOOR)
            d.setTile(rx, ry, (std::rand() % 2 == 0) ? GOLD : POTION);
    }

    // Spawn monsters in rooms after the first one. Deeper = more/stronger.
    const std::string names[] = { "rat", "goblin", "skeleton", "orc", "troll" };
    const char glyphs[]       = {  'r',    'g',       's',        'o',    'T'   };
    int monsterCount = randRange(3, 5) + depth;
    for (int i = 0; i < monsterCount; ++i) {
        const Room& r = rooms[randRange(1, (int)rooms.size() - 1)];
        int mx = randRange(r.x, r.x + r.w - 1);
        int my = randRange(r.y, r.y + r.h - 1);
        if (d.tileAt(mx, my) != FLOOR) continue;

        int tier = std::min((int)(sizeof(glyphs) - 1), randRange(0, 1 + depth));
        Monster m;
        m.x = mx; m.y = my;
        m.glyph = glyphs[tier];
        m.name = names[tier];
        m.hp = 4 + tier * 3 + depth;
        m.attack = 1 + tier + depth / 2;
        m.alive = true;
        d.monsters.push_back(m);
    }

    return d;
}

// ----- Find a living monster at a tile -------------------------------------

int monsterIndexAt(const Dungeon& d, int x, int y) {
    for (size_t i = 0; i < d.monsters.size(); ++i)
        if (d.monsters[i].alive && d.monsters[i].x == x && d.monsters[i].y == y)
            return (int)i;
    return -1;
}

// ----- Rendering -----------------------------------------------------------

std::string messageLog;

void render(const Dungeon& d, const Player& p) {
    clearScreen();

    // Build a display buffer from the map, then overlay entities.
    std::vector<std::string> buf = d.map;
    for (const auto& m : d.monsters)
        if (m.alive) buf[m.y][m.x] = m.glyph;
    buf[p.y][p.x] = PLAYER;

    std::cout << "=== ASCII Roguelike  |  Depth: " << p.level << " ===\n";
    for (const auto& row : buf) std::cout << row << "\n";

    std::cout << "\nHP: " << p.hp << "/" << p.maxHp
              << "   ATK: " << p.attack
              << "   Gold: " << p.gold
              << "   Potions: " << p.potions << "\n";
    std::cout << "Move: W/A/S/D   Drink potion: Q   Quit: X\n";
    std::cout << "Legend: @ you  # wall  . floor  > stairs  $ gold  ! potion\n";
    std::cout << "        r/g/s/o/T monsters (rat..troll)\n";
    if (!messageLog.empty())
        std::cout << "\n> " << messageLog << "\n";
}

// ----- Monster turn --------------------------------------------------------

void monstersAct(Dungeon& d, Player& p) {
    for (auto& m : d.monsters) {
        if (!m.alive) continue;
        int dx = p.x - m.x;
        int dy = p.y - m.y;
        int dist = std::abs(dx) + std::abs(dy);

        if (dist == 1) {
            // Adjacent: attack the player.
            p.hp -= m.attack;
            messageLog += "  The " + m.name + " hits you for "
                        + std::to_string(m.attack) + ".";
        } else if (dist <= 6) {
            // Within sight: step toward the player along the larger axis.
            int nx = m.x, ny = m.y;
            if (std::abs(dx) > std::abs(dy)) nx += (dx > 0 ? 1 : -1);
            else                             ny += (dy > 0 ? 1 : -1);

            char t = d.tileAt(nx, ny);
            bool blocked = (t == WALL) || (nx == p.x && ny == p.y)
                           || monsterIndexAt(d, nx, ny) != -1;
            if (!blocked) { m.x = nx; m.y = ny; }
        }
    }
}

// ----- Main game loop ------------------------------------------------------

int main() {
    std::srand((unsigned)std::time(nullptr));

    Player p;
    p.maxHp = 20; p.hp = 20; p.attack = 3;
    p.gold = 0; p.potions = 1; p.level = 1;

    Dungeon d = generateDungeon(p.level, p.x, p.y);

    bool running = true;
    while (running) {
        render(d, p);

        if (p.hp <= 0) {
            std::cout << "\n*** You died on depth " << p.level
                      << " with " << p.gold << " gold. ***\n";
            std::cout << "Better luck next descent!\n";
            break;
        }

        std::cout << "\nYour move: ";
        char cmd;
        if (!(std::cin >> cmd)) break;

        messageLog.clear();
        int nx = p.x, ny = p.y;

        switch (cmd) {
            case 'w': case 'W': ny--; break;
            case 's': case 'S': ny++; break;
            case 'a': case 'A': nx--; break;
            case 'd': case 'D': nx++; break;
            case 'q': case 'Q':
                if (p.potions > 0 && p.hp < p.maxHp) {
                    int heal = 8;
                    p.hp = std::min(p.maxHp, p.hp + heal);
                    p.potions--;
                    messageLog = "You drink a potion and recover " +
                                 std::to_string(heal) + " HP.";
                } else if (p.potions == 0) {
                    messageLog = "You have no potions.";
                } else {
                    messageLog = "You are already at full health.";
                }
                monstersAct(d, p);
                continue;
            case 'x': case 'X':
                running = false;
                continue;
            default:
                messageLog = "Unknown command.";
                continue;
        }

        // Is a monster there? Attack instead of moving.
        int mi = monsterIndexAt(d, nx, ny);
        if (mi != -1) {
            Monster& m = d.monsters[mi];
            m.hp -= p.attack;
            messageLog = "You hit the " + m.name + " for "
                       + std::to_string(p.attack) + ".";
            if (m.hp <= 0) {
                m.alive = false;
                messageLog += "  The " + m.name + " dies!";
                p.gold += randRange(1, 5);
            }
            monstersAct(d, p);
            continue;
        }

        // Otherwise try to move.
        char dest = d.tileAt(nx, ny);
        if (dest == WALL) {
            messageLog = "A wall blocks your way.";
            continue;
        }

        p.x = nx; p.y = ny;

        // Resolve what we stepped onto.
        if (dest == GOLD) {
            int g = randRange(3, 12);
            p.gold += g;
            d.setTile(nx, ny, FLOOR);
            messageLog = "You pick up " + std::to_string(g) + " gold.";
        } else if (dest == POTION) {
            p.potions++;
            d.setTile(nx, ny, FLOOR);
            messageLog = "You find a healing potion.";
        } else if (dest == STAIRS) {
            // Descend to a new, harder level.
            p.level++;
            p.maxHp += 3;
            p.hp = p.maxHp;       // full heal on descent
            p.attack += 1;
            d = generateDungeon(p.level, p.x, p.y);
            messageLog = "You descend to depth " + std::to_string(p.level) + "!";
            continue;
        }

        monstersAct(d, p);
    }

    std::cout << "\nThanks for playing!\n";
    return 0;
}
