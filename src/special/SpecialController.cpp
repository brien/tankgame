#include "SpecialController.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace Special {
void ValidateDefinition(const ChargeDefinition& d) {
    auto positive = [](double n) { return std::isfinite(n) && n > 0; };
    if (d.id.empty() || (d.kind != PolicyKind::Damage && d.kind != PolicyKind::Timed) ||
        (d.kind == PolicyKind::Damage && (!positive(d.damagePerActivation) || d.secondsPerActivation != 0)) ||
        (d.kind == PolicyKind::Timed && (!positive(d.secondsPerActivation) || d.damagePerActivation != 0)))
        throw std::invalid_argument("invalid special charging definition: " + d.id);
}
class DamageChargePolicy final : public IChargePolicy {
public:
    explicit DamageChargePolicy(double threshold) : threshold(threshold) {}
    double Update(double) override { return 0; }
    double OnCombatResult(const CombatResult& r) override {
        return r.hostile && r.origin == AttackOrigin::Normal ? std::min(1.0, r.actualDamage / threshold) : 0;
    }
    void Reset(ResetReason) override {}
private:
    double threshold;
};
class TimedChargePolicy final : public IChargePolicy {
public:
    explicit TimedChargePolicy(double seconds) : seconds(seconds) {}
    double Update(double dt) override { return std::min(1.0, dt / seconds); }
    double OnCombatResult(const CombatResult&) override { return 0; }
    void Reset(ResetReason) override {}
    double SecondsRemaining(double progress) const override { return (1 - progress) * seconds; }
private:
    double seconds;
};
std::unique_ptr<IChargePolicy> CreateChargePolicy(const ChargeDefinition& d) {
    ValidateDefinition(d);
    switch (d.kind) {
    case PolicyKind::Damage: return std::unique_ptr<IChargePolicy>(new DamageChargePolicy(d.damagePerActivation));
    case PolicyKind::Timed: return std::unique_ptr<IChargePolicy>(new TimedChargePolicy(d.secondsPerActivation));
    }
    throw std::invalid_argument("unknown special policy");
}
SpecialController::SpecialController(const ChargeDefinition& d) : definition(d), policy(CreateChargePolicy(d)) {}
bool SpecialController::Grant(double amount) {
    if (!std::isfinite(amount) || amount < 0) return false;
    const bool wasFull = progress == 1;
    progress += std::min(amount, 1 - progress);
    if (!wasFull && progress == 1) transitions.charged = true;
    return true;
}
void SpecialController::Update(double dt) {
    if (!std::isfinite(dt) || dt < 0) return;
    rejectionCooldown = std::max(0.0, rejectionCooldown - dt);
    Grant(policy->Update(dt));
}
void SpecialController::OnCombatResult(const CombatResult& r) {
    if (!std::isfinite(r.actualDamage) || r.actualDamage < 0 || r.attacker < 0) return;
    Grant(policy->OnCombatResult(r));
}
void SpecialController::Reset(ResetReason reason) {
    if (reason == ResetReason::Transport) return;
    progress = 0;
    rejectionCooldown = 0;
    transitions = {};
    policy->Reset(reason);
}
Status SpecialController::GetStatus(const WeaponContext& w) const {
    Status s;
    s.progress = progress;
    s.storedActivations = progress == 1 ? 1 : 0;
    s.policyId = definition.id;
    s.policyKind = definition.kind;
    s.secondsRemaining = policy->SecondsRemaining(progress);
    s.state = !w.livingControlledTank ? ActivationState::NoControlledTank :
        !w.supported ? ActivationState::UnsupportedAttack :
        progress < 1 ? ActivationState::Charging :
        !std::isfinite(w.recoverySeconds) || w.recoverySeconds > 0 ? ActivationState::WeaponRecovering : ActivationState::Ready;
    return s;
}
bool SpecialController::Spend() {
    if (progress != 1) return false;
    progress = 0;
    transitions.activated = true;
    rejectionCooldown = .5;
    return true;
}
void SpecialController::Reject() {
    if (rejectionCooldown > 0) return;
    transitions.rejected = true;
    rejectionCooldown = .5;
}
Transitions SpecialController::TakeTransitions() {
    auto result = transitions;
    transitions = {};
    return result;
}
}
