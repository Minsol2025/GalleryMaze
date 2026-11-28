#pragma once
#include <array>
#include <filesystem>
#include <string>
#include <vector>

struct Point {
    double x{}, z{};
};
double distance(Point a, Point b);

class Maze {
public:
    static constexpr int size = 21;
    static constexpr double cell = 2.0;
    static Point center(int col, int row);
    bool wall(int col, int row) const;
    explicit Maze(const std::filesystem::path& file);

    Point start, exit;
    std::array<Point, 4> pedestals{};
    std::array<Point, 8> shards{};
    std::array<std::string, size> rows;
};

class Game {
public:
    enum class Phase { Start, Playing, Cleared };
    explicit Game(const Maze& maze) : map(maze), player(maze.start) {}
    void reset();
    void update(double dt, double forward, double strafe, double turn);
    void advanceTime(double dt);
    int nearbyPedestal() const;
    int usablePedestal() const;
    bool place(int index);
    bool exitOpen() const { return filled == 4; }
    double radius(int index) const;

    const Maze& map;
    Point player;
    double yaw = 0, elapsed = 0, animation = 0;
    int inventory = 0, filled = 0;
    std::array<bool, 8> collected{};
    std::array<double, 4> lightAge{-1, -1, -1, -1};
    Phase phase = Phase::Start;

private:
    void resolve(Point previous);
};
