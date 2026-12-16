#pragma once

#include "InputHandler.h"

class GameCubeInputHandler : public InputHandler
{
public:
    const char* SpecialHint() const override { return "Pad button 6 / 7"; }
    void HandleInput(Tank& tank) override;
};
