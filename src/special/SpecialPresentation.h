#pragma once
#include "SpecialController.h"
#include <string>
namespace Special {
// Owned by Player, advanced by simulation. Rendering only reads this state.
class SpecialPresentation {
public:
    void Update(double dt, const Transitions& transitions);
    float Pulse() const { return static_cast<float>(pulse); }
    const std::string& Feedback() const { return feedback; }
    static std::string StateLabel(const Status& status, const std::string& inputHint);
    static std::string RuleLabel(const Status& status);
private:
    double pulse = 0;
    std::string feedback;
};
}
