#pragma once

#include "InputHandler.h"

class KeyboardMouseInputHandler : public InputHandler
{
    bool usingPad = false;
public:
    const char* SpecialHint() const override { return usingPad ? "RB / R-stick" : "Right mouse"; }
    void HandleInput(Tank& tank) override;
};
