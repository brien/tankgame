#pragma once

// Forward declaration
class Tank;

// Base interface for input handling
class InputHandler
{
public:
    virtual ~InputHandler() = default;
    virtual const char* SpecialHint() const { return "Special"; }
    virtual void HandleInput(Tank& tank) = 0;
};
