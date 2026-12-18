#pragma once
#include <memory>
#include <string>

namespace Special {
enum class PolicyKind { Damage, Timed };
enum class ResetReason { NewSession, Death, Respawn, NewRound, Transport };
enum class AttackOrigin { Normal, Special };
enum class ActivationState { Ready, Charging, WeaponRecovering, NoControlledTank, UnsupportedAttack };
struct ChargeDefinition {
    std::string id;
    PolicyKind kind = PolicyKind::Damage;
    double damagePerActivation = 0;
    double secondsPerActivation = 0;
};
void ValidateDefinition(const ChargeDefinition& definition);
struct CombatResult {
    int attacker = -1;
    int target = 0;
    bool hostile = false;
    AttackOrigin origin = AttackOrigin::Normal;
    double actualDamage = 0;
    bool killed = false;
    unsigned long long attackerGeneration = 0;
};
struct WeaponContext {
    bool livingControlledTank = false;
    bool supported = false;
    double recoverySeconds = 0;
};
struct Status {
    double progress = 0;
    int storedActivations = 0;
    ActivationState state = ActivationState::NoControlledTank;
    std::string policyId;
    PolicyKind policyKind = PolicyKind::Damage;
    double secondsRemaining = -1;
};
struct Transitions {
    bool charged = false;
    bool activated = false;
    bool rejected = false;
};
class IChargePolicy {
public:
    virtual ~IChargePolicy() = default;
    virtual double Update(double dt) = 0;
    virtual double OnCombatResult(const CombatResult& result) = 0;
    virtual void Reset(ResetReason reason) = 0;
    virtual double SecondsRemaining(double progress) const { return -1; }
};
std::unique_ptr<IChargePolicy> CreateChargePolicy(const ChargeDefinition& definition);
class SpecialController {
public:
    explicit SpecialController(const ChargeDefinition& definition);
    void Update(double dt);
    void OnCombatResult(const CombatResult& result);
    bool Grant(double activations);
    void Reset(ResetReason reason);
    Status GetStatus(const WeaponContext& weapon) const;
    bool Spend();
    void Reject();
    Transitions TakeTransitions();
private:
    ChargeDefinition definition;
    std::unique_ptr<IChargePolicy> policy;
    double progress = 0;
    double rejectionCooldown = 0;
    Transitions transitions;
};
}
