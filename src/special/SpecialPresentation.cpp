#include "SpecialPresentation.h"
#include <algorithm>
#include <cmath>
namespace Special {
void SpecialPresentation::Update(double dt, const Transitions& t) {
    if (std::isfinite(dt) && dt >= 0) pulse = std::max(0.0, pulse - dt);
    if (pulse == 0) feedback.clear();
    if (t.activated) { pulse = .4; feedback = "Special fired"; }
    else if (t.charged) { pulse = .4; feedback = "Special charged"; }
    else if (t.rejected && pulse == 0) { pulse = .2; feedback = "Special unavailable"; }
}
std::string SpecialPresentation::StateLabel(const Status& s, const std::string& hint) {
    switch (s.state) {
    case ActivationState::Ready: return "Special ready: " + hint;
    case ActivationState::Charging: return "Special: " + std::to_string(static_cast<int>(s.progress * 100)) + "%";
    case ActivationState::WeaponRecovering: return "Special charged: weapon recovering";
    case ActivationState::NoControlledTank: return "Special inactive";
    case ActivationState::UnsupportedAttack: return "No special for this weapon";
    }
    return "";
}
std::string SpecialPresentation::RuleLabel(const Status& s) {
    switch (s.policyKind) {
    case PolicyKind::Damage: return "Charge: normal damage to opponents";
    case PolicyKind::Timed: return "Charge: time alive";
    }
    return "";
}
}
