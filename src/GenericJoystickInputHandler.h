#pragma once

#include "InputHandler.h"

class GenericJoystickInputHandler : public InputHandler
{
public:
    const char* SpecialHint() const override { return "Pad button 6 / 12"; }
    void HandleInput(Tank& tank) override;
};
