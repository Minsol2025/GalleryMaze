#pragma once
#include <array>
#include <filesystem>
#include <vector>

struct ProfilePoint { float radius, height; };
struct Vec3 { float x, y, z; };
struct Vertex { Vec3 position, normal; };
struct Mesh {
    std::vector<std::array<Vertex, 3>> triangles;
    float minY{}, maxY{}, maxRadius{};
};
Mesh loadObject(const std::filesystem::path& file, const std::vector<ProfilePoint>& fallback);
void drawObject(const Mesh& mesh, float x, float y, float z, float height, float angle,
                bool smooth = true);

class Modeler {
public:
    void begin(int pedestal);
    bool active() const { return slot >= 0; }
    int current() const { return slot; }
    void cancel() { slot = -1; }
    void key(unsigned char key);
    bool update(double dt);
    void draw(int width, int height, double animation) const;
    void mouse(int button, int state, int x, int y, int width, int height);
    void drag(int x, int y, int width, int height);
    const Mesh& getMesh(int index) const { return works[index]; }
    const std::array<float, 3>& getColor(int index) const { return colors[index]; }

private:
    void rebuild();
    int slot = -1, selected = -1, curve = 1, palette = 0;
    int sweep = 360;
    bool smooth = true, wire = false, dragging = false;
    double firing = -1;
    std::vector<ProfilePoint> points;
    Mesh draft;
    std::array<Mesh, 4> works;
    std::array<std::array<float, 3>, 4> colors{};
};
