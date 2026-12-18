#include <gtest/gtest.h>
#include "../src/special/SpecialController.h"
#include "../src/special/SpecialPresentation.h"
#include <limits>
using namespace Special;
namespace {
ChargeDefinition Damage() { return {"damage", PolicyKind::Damage, 100, 0}; }
ChargeDefinition Timed() { return {"timed", PolicyKind::Timed, 0, 12}; }
WeaponContext Weapon() { return {true, true, 0}; }
CombatResult Hit(double damage) { return {0, 5, true, AttackOrigin::Normal, damage, false}; }
}
TEST(SpecialController, DamageAccruesSaturatesAndSpendsOneActivation) {
    SpecialController controller(Damage());
    controller.OnCombatResult(Hit(25));
    EXPECT_DOUBLE_EQ(controller.GetStatus(Weapon()).progress, .25);
    EXPECT_FALSE(controller.Spend());
    controller.OnCombatResult(Hit(200));
    EXPECT_EQ(controller.GetStatus(Weapon()).storedActivations, 1);
    EXPECT_TRUE(controller.TakeTransitions().charged);
    controller.OnCombatResult(Hit(200));
    EXPECT_FALSE(controller.TakeTransitions().charged);
    EXPECT_TRUE(controller.Spend());
    EXPECT_DOUBLE_EQ(controller.GetStatus(Weapon()).progress, 0);
    EXPECT_TRUE(controller.TakeTransitions().activated);
    EXPECT_FALSE(controller.Spend());
}
TEST(SpecialController, PoliciesIgnoreIneligibleFactsAndHaveSeparateInstances) {
    SpecialController damage(Damage()), timed(Timed()), other(Damage());
    for (auto r : {Hit(50), Hit(50)}) {
        r.hostile = false; damage.OnCombatResult(r);
        r.hostile = true; r.origin = AttackOrigin::Special; damage.OnCombatResult(r);
    }
    EXPECT_DOUBLE_EQ(damage.GetStatus(Weapon()).progress, 0);
    damage.OnCombatResult(Hit(50)); timed.OnCombatResult(Hit(50));
    timed.Update(3); damage.Update(3);
    EXPECT_DOUBLE_EQ(damage.GetStatus(Weapon()).progress, .5);
    EXPECT_DOUBLE_EQ(timed.GetStatus(Weapon()).progress, .25);
    EXPECT_DOUBLE_EQ(timed.GetStatus(Weapon()).secondsRemaining, 9);
    EXPECT_DOUBLE_EQ(other.GetStatus(Weapon()).progress, 0);
}
TEST(SpecialController, TimedAccrualIsIndependentOfFrameSubdivision) {
    SpecialController single(Timed()), split(Timed());
    single.Update(6);
    for (int i = 0; i < 600; ++i) split.Update(.01);
    EXPECT_NEAR(single.GetStatus(Weapon()).progress, split.GetStatus(Weapon()).progress, 1e-12);
    for (int i = 0; i < 601; ++i) split.Update(.01);
    EXPECT_DOUBLE_EQ(split.GetStatus(Weapon()).progress, 1);
}
TEST(SpecialController, InvalidInputsNeverCorruptProgress) {
    SpecialController controller(Timed());
    controller.Grant(.25);
    for (double bad : {-1., std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) {
        EXPECT_FALSE(controller.Grant(bad));
        controller.Update(bad); controller.OnCombatResult(Hit(bad));
        EXPECT_DOUBLE_EQ(controller.GetStatus(Weapon()).progress, .25);
    }
    auto d = Damage(); d.damagePerActivation = 0;
    EXPECT_THROW(SpecialController invalid(d), std::invalid_argument);
    d = Damage(); d.secondsPerActivation = 12;
    EXPECT_THROW(SpecialController invalid(d), std::invalid_argument);
    d = Damage(); d.kind = static_cast<PolicyKind>(99);
    EXPECT_THROW(SpecialController invalid(d), std::invalid_argument);
}
TEST(SpecialController, StatusIsReadOnlyAndSeparatesWeaponRecovery) {
    SpecialController controller(Damage());
    EXPECT_EQ(controller.GetStatus(Weapon()).state, ActivationState::Charging);
    controller.Grant(1);
    auto w = Weapon(); w.recoverySeconds = .2;
    EXPECT_EQ(controller.GetStatus(w).state, ActivationState::WeaponRecovering);
    EXPECT_EQ(controller.GetStatus(Weapon()).state, ActivationState::Ready);
    w.livingControlledTank = false;
    EXPECT_EQ(controller.GetStatus(w).state, ActivationState::NoControlledTank);
    w = Weapon(); w.supported = false;
    EXPECT_EQ(controller.GetStatus(w).state, ActivationState::UnsupportedAttack);
    EXPECT_TRUE(controller.TakeTransitions().charged);
    EXPECT_FALSE(controller.TakeTransitions().charged);
}
TEST(SpecialController, ExplicitResetsPreserveOnlyTransport) {
    SpecialController controller(Timed());
    for (auto reason : {ResetReason::NewSession, ResetReason::Death, ResetReason::Respawn, ResetReason::NewRound}) {
        controller.Grant(.7); controller.Reset(ResetReason::Transport);
        EXPECT_DOUBLE_EQ(controller.GetStatus(Weapon()).progress, .7);
        controller.Reset(reason);
        EXPECT_DOUBLE_EQ(controller.GetStatus(Weapon()).progress, 0);
        EXPECT_FALSE(controller.TakeTransitions().charged);
    }
}
TEST(SpecialController, HeldRejectionsAreThrottledAndPresentationDoesNotConsumeStatus) {
    SpecialController controller(Timed());
    controller.Reject(); EXPECT_TRUE(controller.TakeTransitions().rejected);
    controller.Reject(); EXPECT_FALSE(controller.TakeTransitions().rejected);
    controller.Update(.5); controller.Reject(); EXPECT_TRUE(controller.TakeTransitions().rejected);
    SpecialPresentation presentation;
    presentation.Update(0, {true, false, false});
    EXPECT_EQ(presentation.Feedback(), "Special charged");
    EXPECT_GT(presentation.Pulse(), 0);
    presentation.Update(.5, {}); EXPECT_TRUE(presentation.Feedback().empty());
    EXPECT_EQ(SpecialPresentation::RuleLabel(controller.GetStatus(Weapon())), "Charge: time alive");
    controller.Grant(1);
    EXPECT_EQ(SpecialPresentation::StateLabel(controller.GetStatus(Weapon()), "Right mouse"), "Special ready: Right mouse");
}

TEST(SpecialController, SuccessfulUseSuppressesImmediateHeldRejectionFeedback) {
    SpecialController controller(Damage());
    controller.Grant(1); controller.Spend(); controller.Reject();
    const auto transitions = controller.TakeTransitions();
    EXPECT_TRUE(transitions.activated);
    EXPECT_FALSE(transitions.rejected);
    SpecialPresentation presentation;
    presentation.Update(0, transitions);
    EXPECT_EQ(presentation.Feedback(), "Special fired");
    presentation.Update(.1, {false, false, true});
    EXPECT_EQ(presentation.Feedback(), "Special fired");
    controller.Update(.5); controller.Reject();
    EXPECT_TRUE(controller.TakeTransitions().rejected);
}
