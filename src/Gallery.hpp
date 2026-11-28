#pragma once
#include "Game.hpp"
#include "Modeler.hpp"

enum class ViewMode { FirstPerson, ThirdPerson };

class Gallery {
public:
    void initialize();
    void draw(const Game& game, const Modeler& modeler, const Mesh& pedestal,
              const Mesh& shard, int width, int height, ViewMode view = ViewMode::FirstPerson) const;
private:
    unsigned int walls = 0, wood = 0;
};
