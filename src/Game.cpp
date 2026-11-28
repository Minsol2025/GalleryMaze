#include "Game.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <queue>
#include <stdexcept>

double distance(Point a, Point b) { return std::hypot(a.x-b.x, a.z-b.z); }

Point Maze::center(int col, int row) {
    return {(col + 0.5)*cell, (row + 0.5)*cell};
}

bool Maze::wall(int col, int row) const {
    return col < 0 || row < 0 || col >= size || row >= size || rows[row][col] == '#';
}

Maze::Maze(const std::filesystem::path& file) {
    std::ifstream input(file);
    auto invalid = [] { throw std::runtime_error("Invalid maze.txt: expected a connected 21 x 21 maze with S, E, 4 T and 8 L."); };
    int starts = 0, exits = 0, pots = 0, lights = 0, paths = 0;
    for (int row = 0; row < size; ++row) {
        if (!std::getline(input, rows[row])) invalid();
        if (!rows[row].empty() && rows[row].back() == '\r') rows[row].pop_back();
        if (rows[row].size() != size) invalid();
        for (int col = 0; col < size; ++col) {
            const auto point = center(col, row);
            const char tile = rows[row][col];
            if (tile != '#') ++paths;
            switch (tile) {
                case '#': case '.': break;
                case 'S': start = point; ++starts; break;
                case 'E': exit = point; ++exits; break;
                case 'T': if (pots >= 4) invalid(); pedestals[pots++] = point; break;
                case 'L': if (lights >= 8) invalid(); shards[lights++] = point; break;
                default: invalid();
            }
        }
    }
    std::string extra;
    if (std::getline(input, extra) || starts != 1 || exits != 1 || pots != 4 || lights != 8) invalid();

    std::array<std::array<bool, size>, size> visited{};
    std::queue<std::array<int, 2>> frontier;
    const int sx = int(start.x/cell), sz = int(start.z/cell);
    visited[sz][sx] = true;
    frontier.push({sx, sz});
    int reachable = 0;
    bool exitAdjacent = false;
    while (!frontier.empty()) {
        const auto [x, z] = frontier.front();
        frontier.pop();
        ++reachable;
        for (auto [dx, dz] : {std::array<int,2>{1,0}, {-1,0}, {0,1}, {0,-1}}) {
            const int nx = x + dx, nz = z + dz;
            if (wall(nx, nz) || visited[nz][nx]) continue;
            if (rows[nz][nx] == 'E') {
                exitAdjacent = true;
                continue;
            }
            visited[nz][nx] = true;
            frontier.push({nx, nz});
        }
    }
    if (reachable != paths - 1 || !exitAdjacent) invalid();
}

void Game::reset() {
    player = map.start;
    const int col = int(player.x/Maze::cell), row = int(player.z/Maze::cell);
    yaw = 0;
    for (const auto& direction : {std::array<int,3>{0,-1,0},{1,0,90},{0,1,180},{-1,0,-90}}) {
        const int x = col+direction[0], z = row+direction[1];
        if (!map.wall(x,z) && map.rows[z][x] != 'E') {
            yaw = direction[2];
            break;
        }
    }
    elapsed = animation = 0;
    inventory = filled = 0;
    collected.fill(false);
    lightAge.fill(-1);
    phase = Phase::Playing;
}

void Game::resolve(Point previous) {
    constexpr double radius = 0.3;
    const int col = int(std::floor(player.x/Maze::cell)), row = int(std::floor(player.z/Maze::cell));
    for (int pass = 0; pass < 4; ++pass) {
        for (int z = row-1; z <= row+1; ++z) {
            for (int x = col-1; x <= col+1; ++x) {
                if (!map.wall(x,z) && (exitOpen() || map.rows[z][x] != 'E')) continue;
                const double left = x*Maze::cell, top = z*Maze::cell;
                const double dx = player.x - std::clamp(player.x, left, left + Maze::cell);
                const double dz = player.z - std::clamp(player.z, top, top + Maze::cell);
                const double gap = std::hypot(dx, dz);
                if (gap >= radius) continue;
                if (gap < 1e-8) { player = previous; return; }
                player.x += dx*(radius/gap - 1);
                player.z += dz*(radius/gap - 1);
            }
        }
        for (Point stand : map.pedestals) {
            const double gap = distance(player, stand);
            const double combined = radius + 0.45;
            if (gap >= combined) continue;
            if (gap < 1e-8) { player = previous; return; }
            player.x += (player.x-stand.x)*(combined/gap - 1);
            player.z += (player.z-stand.z)*(combined/gap - 1);
        }
    }
}

void Game::advanceTime(double dt) {
    animation += dt;
    if (phase != Phase::Playing) return;
    elapsed += dt;
    for (double& age : lightAge) if (age >= 0) age += dt;
}

void Game::update(double dt, double forward, double strafe, double turn) {
    advanceTime(dt);
    if (phase != Phase::Playing) return;
    yaw = std::remainder(yaw + turn*120*dt, 360.0);
    const double angle = yaw*3.141592653589793/180;
    const double step = dt*3/std::max(1.0, std::hypot(forward, strafe));
    const Point previous = player;
    player.x += step*(std::sin(angle)*forward + std::cos(angle)*strafe);
    player.z += step*(-std::cos(angle)*forward + std::sin(angle)*strafe);
    resolve(previous);
    for (std::size_t i = 0; i < collected.size(); ++i) {
        if (!collected[i] && distance(player, map.shards[i]) <= 0.7) {
            collected[i] = true;
            ++inventory;
        }
    }
    if (exitOpen() && distance(player, map.exit) <= 1.0) phase = Phase::Cleared;
}

int Game::nearbyPedestal() const {
    int nearest = -1;
    double best = 1.6;
    for (int i = 0; i < 4; ++i) {
        const double gap = distance(player, map.pedestals[i]);
        if (lightAge[i] < 0 && gap <= best) { best = gap; nearest = i; }
    }
    return nearest;
}

int Game::usablePedestal() const {
    return phase == Phase::Playing && inventory >= 2 ? nearbyPedestal() : -1;
}

bool Game::place(int index) {
    if (index < 0 || index >= 4 || usablePedestal() != index) return false;
    inventory -= 2;
    lightAge[index] = 0;
    ++filled;
    return true;
}

double Game::radius(int index) const {
    if (lightAge[index] < 0) return 0;
    return 6*std::min(lightAge[index]/2, 1.0)*(1 + 0.25*(filled-1));
}
