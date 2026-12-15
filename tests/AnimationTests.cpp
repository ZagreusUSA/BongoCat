#include "pch.h"

#include "core/Animation.h"
#include "core/AppState.h"
#include "core/Timing.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace BongoCatUnitTest
{
namespace
{

AppState MakeState(AnimState anim = AnimState::Idle, AnimState nextPaw = AnimState::PawLeft)
{
    AppState state;
    state.anim = anim;
    state.nextPaw = nextPaw;
    return state;
}

void ExpectAnim(AnimState expected, const AppState& state)
{
    Assert::AreEqual(static_cast<int>(expected), static_cast<int>(state.anim));
}

void ExpectNextPaw(AnimState expected, const AppState& state)
{
    Assert::AreEqual(static_cast<int>(expected), static_cast<int>(state.nextPaw));
}

} // namespace

TEST_CLASS(AnimationTests)
{
public:
    TEST_METHOD(AnimFrame_MapsEachState)
    {
        Assert::AreEqual(static_cast<int>(Frame::Rest), static_cast<int>(Animation::AnimFrame(AnimState::Idle)));
        Assert::AreEqual(static_cast<int>(Frame::Left), static_cast<int>(Animation::AnimFrame(AnimState::PawLeft)));
        Assert::AreEqual(static_cast<int>(Frame::Right), static_cast<int>(Animation::AnimFrame(AnimState::PawRight)));
        Assert::AreEqual(static_cast<int>(Frame::Blink), static_cast<int>(Animation::AnimFrame(AnimState::Blink)));
        Assert::AreEqual(static_cast<int>(Frame::Blink), static_cast<int>(Animation::AnimFrame(AnimState::Sleep0)));
        Assert::AreEqual(static_cast<int>(Frame::Blink), static_cast<int>(Animation::AnimFrame(AnimState::Sleep1)));
        Assert::AreEqual(static_cast<int>(Frame::Blink), static_cast<int>(Animation::AnimFrame(AnimState::Sleep2)));
        Assert::AreEqual(static_cast<int>(Frame::Blink), static_cast<int>(Animation::AnimFrame(AnimState::Sleep3)));
        Assert::AreEqual(static_cast<int>(Frame::Blink), static_cast<int>(Animation::AnimFrame(AnimState::Pet0)));
        Assert::AreEqual(static_cast<int>(Frame::Blink), static_cast<int>(Animation::AnimFrame(AnimState::Pet1)));
        Assert::AreEqual(static_cast<int>(Frame::Blink), static_cast<int>(Animation::AnimFrame(AnimState::Pet2)));
    }

    TEST_METHOD(AnimSleepPhase_MapsOnlySleepOverlayStates)
    {
        Assert::AreEqual(-1, Animation::AnimSleepPhase(AnimState::Idle));
        Assert::AreEqual(-1, Animation::AnimSleepPhase(AnimState::PawLeft));
        Assert::AreEqual(-1, Animation::AnimSleepPhase(AnimState::PawRight));
        Assert::AreEqual(-1, Animation::AnimSleepPhase(AnimState::Blink));
        Assert::AreEqual(-1, Animation::AnimSleepPhase(AnimState::Sleep0));
        Assert::AreEqual(0, Animation::AnimSleepPhase(AnimState::Sleep1));
        Assert::AreEqual(1, Animation::AnimSleepPhase(AnimState::Sleep2));
        Assert::AreEqual(2, Animation::AnimSleepPhase(AnimState::Sleep3));
        Assert::AreEqual(-1, Animation::AnimSleepPhase(AnimState::Pet0));
        Assert::AreEqual(-1, Animation::AnimSleepPhase(AnimState::Pet1));
        Assert::AreEqual(-1, Animation::AnimSleepPhase(AnimState::Pet2));
    }

    TEST_METHOD(AnimPetPhase_MapsOnlyPetOverlayStates)
    {
        Assert::AreEqual(-1, Animation::AnimPetPhase(AnimState::Idle));
        Assert::AreEqual(-1, Animation::AnimPetPhase(AnimState::PawLeft));
        Assert::AreEqual(-1, Animation::AnimPetPhase(AnimState::PawRight));
        Assert::AreEqual(-1, Animation::AnimPetPhase(AnimState::Blink));
        Assert::AreEqual(-1, Animation::AnimPetPhase(AnimState::Sleep0));
        Assert::AreEqual(-1, Animation::AnimPetPhase(AnimState::Sleep1));
        Assert::AreEqual(-1, Animation::AnimPetPhase(AnimState::Sleep2));
        Assert::AreEqual(-1, Animation::AnimPetPhase(AnimState::Sleep3));
        Assert::AreEqual(0, Animation::AnimPetPhase(AnimState::Pet0));
        Assert::AreEqual(1, Animation::AnimPetPhase(AnimState::Pet1));
        Assert::AreEqual(2, Animation::AnimPetPhase(AnimState::Pet2));
    }

    TEST_METHOD(AnimFrame_InvalidStateFallsBackToRest)
    {
        Assert::AreEqual(static_cast<int>(Frame::Rest),
                         static_cast<int>(Animation::AnimFrame(static_cast<AnimState>(99))));
    }

    TEST_METHOD(AnimRequiredTimers_HiddenArmsNothing)
    {
        for (const AnimState anim : {AnimState::Idle, AnimState::PawLeft, AnimState::PawRight,
                                     AnimState::Blink, AnimState::Sleep0, AnimState::Sleep1,
                                     AnimState::Sleep2, AnimState::Sleep3,
                                     AnimState::Pet0, AnimState::Pet1, AnimState::Pet2})
        {
            const TimerSet timers = Animation::AnimRequiredTimers(false, anim);
            Assert::IsFalse(timers.tick);
            Assert::IsFalse(timers.paw);
            Assert::IsFalse(timers.blinkFrame);
            Assert::IsFalse(timers.sleep);
            Assert::IsFalse(timers.pet);
        }
    }

    TEST_METHOD(AnimRequiredTimers_VisibleIdleArmsOnlyTick)
    {
        const TimerSet timers = Animation::AnimRequiredTimers(true, AnimState::Idle);
        Assert::IsTrue(timers.tick);
        Assert::IsFalse(timers.paw);
        Assert::IsFalse(timers.blinkFrame);
        Assert::IsFalse(timers.sleep);
        Assert::IsFalse(timers.pet);
    }

    TEST_METHOD(AnimRequiredTimers_PawsArmTickAndPaw)
    {
        for (const AnimState anim : {AnimState::PawLeft, AnimState::PawRight})
        {
            const TimerSet timers = Animation::AnimRequiredTimers(true, anim);
            Assert::IsTrue(timers.tick);
            Assert::IsTrue(timers.paw);
            Assert::IsFalse(timers.blinkFrame);
            Assert::IsFalse(timers.sleep);
            Assert::IsFalse(timers.pet);
        }
    }

    TEST_METHOD(AnimRequiredTimers_BlinkArmsTickAndBlinkFrame)
    {
        const TimerSet timers = Animation::AnimRequiredTimers(true, AnimState::Blink);
        Assert::IsTrue(timers.tick);
        Assert::IsFalse(timers.paw);
        Assert::IsTrue(timers.blinkFrame);
        Assert::IsFalse(timers.sleep);
        Assert::IsFalse(timers.pet);
    }

    TEST_METHOD(AnimRequiredTimers_SleepArmsOnlySleepTimer)
    {
        for (const AnimState anim : {AnimState::Sleep0, AnimState::Sleep1, AnimState::Sleep2, AnimState::Sleep3})
        {
            const TimerSet timers = Animation::AnimRequiredTimers(true, anim);
            Assert::IsFalse(timers.tick);
            Assert::IsFalse(timers.paw);
            Assert::IsFalse(timers.blinkFrame);
            Assert::IsTrue(timers.sleep);
            Assert::IsFalse(timers.pet);
        }
    }

    TEST_METHOD(AnimRequiredTimers_PetArmsTickAndPet)
    {
        for (const AnimState anim : {AnimState::Pet0, AnimState::Pet1, AnimState::Pet2})
        {
            const TimerSet timers = Animation::AnimRequiredTimers(true, anim);
            Assert::IsTrue(timers.tick);
            Assert::IsFalse(timers.paw);
            Assert::IsFalse(timers.blinkFrame);
            Assert::IsFalse(timers.sleep);
            Assert::IsTrue(timers.pet);
        }
    }

    TEST_METHOD(AnimShow_ResetsAnyStateAndIdleTicks)
    {
        for (const AnimState anim : {AnimState::PawLeft, AnimState::PawRight, AnimState::Blink,
                                     AnimState::Sleep0, AnimState::Sleep1, AnimState::Sleep2,
                                     AnimState::Sleep3, AnimState::Pet0, AnimState::Pet1,
                                     AnimState::Pet2})
        {
            AppState state = MakeState(anim);
            state.idleTicks = 12;
            Animation::AnimShow(state);
            ExpectAnim(AnimState::Idle, state);
            Assert::AreEqual(0u, state.idleTicks);
        }
    }

    TEST_METHOD(AnimHide_ResetsAnyStateAndIdleTicks)
    {
        for (const AnimState anim : {AnimState::PawLeft, AnimState::PawRight, AnimState::Blink,
                                     AnimState::Sleep0, AnimState::Sleep1, AnimState::Sleep2,
                                     AnimState::Sleep3, AnimState::Pet0, AnimState::Pet1,
                                     AnimState::Pet2})
        {
            AppState state = MakeState(anim);
            state.idleTicks = 12;
            Animation::AnimHide(state);
            ExpectAnim(AnimState::Idle, state);
            Assert::AreEqual(0u, state.idleTicks);
        }
    }

    TEST_METHOD(AnimStartPaw_PlaysNextPawAndFlips)
    {
        AppState state = MakeState(AnimState::Idle, AnimState::PawLeft);

        Animation::AnimStartPaw(state);

        ExpectAnim(AnimState::PawLeft, state);
        ExpectNextPaw(AnimState::PawRight, state);
    }

    TEST_METHOD(AnimStartPaw_InterruptsBlink)
    {
        AppState state = MakeState(AnimState::Blink, AnimState::PawRight);

        Animation::AnimStartPaw(state);

        ExpectAnim(AnimState::PawRight, state);
        ExpectNextPaw(AnimState::PawLeft, state);
    }

    TEST_METHOD(AnimStartPaw_AlternatesPaws)
    {
        AppState state = MakeState();

        Animation::AnimStartPaw(state);
        ExpectAnim(AnimState::PawLeft, state);

        Animation::AnimStartPaw(state);
        ExpectAnim(AnimState::PawRight, state);

        Animation::AnimStartPaw(state);
        ExpectAnim(AnimState::PawLeft, state);

        ExpectNextPaw(AnimState::PawRight, state);
    }

    TEST_METHOD(AnimOnPawElapsed_ReturnsOnlyPawToIdle)
    {
        for (const AnimState anim : {AnimState::PawLeft, AnimState::PawRight})
        {
            AppState state = MakeState(anim);
            Animation::AnimOnPawElapsed(state);
            ExpectAnim(AnimState::Idle, state);
        }

        AppState blink = MakeState(AnimState::Blink);
        Animation::AnimOnPawElapsed(blink);
        ExpectAnim(AnimState::Blink, blink);

        AppState idle = MakeState();
        Animation::AnimOnPawElapsed(idle);
        ExpectAnim(AnimState::Idle, idle);

        for (const AnimState anim : {AnimState::Pet0, AnimState::Pet1, AnimState::Pet2})
        {
            AppState pet = MakeState(anim);
            Animation::AnimOnPawElapsed(pet);
            ExpectAnim(anim, pet);
        }
    }

    TEST_METHOD(AnimOnTick_BlinksOnlyFromIdleBeforeSleepThreshold)
    {
        AppState idle = MakeState();
        Animation::AnimOnTick(idle);
        ExpectAnim(AnimState::Blink, idle);
        Assert::AreEqual(1u, idle.idleTicks);

        for (const AnimState anim : {AnimState::PawLeft, AnimState::PawRight, AnimState::Blink})
        {
            AppState state = MakeState(anim);
            Animation::AnimOnTick(state);
            ExpectAnim(anim, state);
            Assert::AreEqual(1u, state.idleTicks);
        }
    }

    TEST_METHOD(AnimOnTick_EntersSleepAtThreshold)
    {
        AppState state = MakeState();
        for (unsigned int tick = 1; tick < kSleepIdleTicks; ++tick)
        {
            Animation::AnimOnTick(state);
            ExpectAnim(AnimState::Blink, state);
            Animation::AnimOnBlinkElapsed(state);
            ExpectAnim(AnimState::Idle, state);
        }

        Animation::AnimOnTick(state);
        ExpectAnim(AnimState::Sleep0, state);
        Assert::AreEqual(kSleepIdleTicks, state.idleTicks);
    }

    TEST_METHOD(AnimOnTick_EntersSleepFromBlinkButNotFromPaw)
    {
        AppState blink = MakeState(AnimState::Blink);
        blink.idleTicks = kSleepIdleTicks - 1;
        Animation::AnimOnTick(blink);
        ExpectAnim(AnimState::Sleep0, blink);

        AppState paw = MakeState(AnimState::PawLeft);
        paw.idleTicks = kSleepIdleTicks - 1;
        Animation::AnimOnTick(paw);
        ExpectAnim(AnimState::PawLeft, paw);
    }

    TEST_METHOD(AnimStartPaw_WakesFromSleepAndResetsIdleTicks)
    {
        for (const AnimState anim : {AnimState::Sleep0, AnimState::Sleep1, AnimState::Sleep2, AnimState::Sleep3})
        {
            AppState state = MakeState(anim, AnimState::PawRight);
            state.idleTicks = kSleepIdleTicks;

            Animation::AnimStartPaw(state);

            ExpectAnim(AnimState::PawRight, state);
            ExpectNextPaw(AnimState::PawLeft, state);
            Assert::AreEqual(0u, state.idleTicks);
        }
    }

    TEST_METHOD(AnimWake_WakesSleepAndClearsIdleTicksWithoutInterruptingAwakeStates)
    {
        for (const AnimState anim : {AnimState::Sleep0, AnimState::Sleep1, AnimState::Sleep2, AnimState::Sleep3})
        {
            AppState state = MakeState(anim);
            state.idleTicks = kSleepIdleTicks;
            Animation::AnimWake(state);
            ExpectAnim(AnimState::Idle, state);
            Assert::AreEqual(0u, state.idleTicks);
        }

        for (const AnimState anim : {AnimState::Idle, AnimState::PawLeft, AnimState::PawRight, AnimState::Blink,
                                     AnimState::Pet0, AnimState::Pet1, AnimState::Pet2})
        {
            AppState state = MakeState(anim);
            state.idleTicks = 25;
            Animation::AnimWake(state);
            ExpectAnim(anim, state);
            Assert::AreEqual(0u, state.idleTicks);
        }
    }

    TEST_METHOD(AnimOnSleepElapsed_CyclesSleepPhasesOnly)
    {
        AppState state = MakeState(AnimState::Sleep0);
        Animation::AnimOnSleepElapsed(state);
        ExpectAnim(AnimState::Sleep1, state);
        Animation::AnimOnSleepElapsed(state);
        ExpectAnim(AnimState::Sleep2, state);
        Animation::AnimOnSleepElapsed(state);
        ExpectAnim(AnimState::Sleep3, state);
        Animation::AnimOnSleepElapsed(state);
        ExpectAnim(AnimState::Sleep0, state);

        for (const AnimState anim : {AnimState::Idle, AnimState::PawLeft, AnimState::PawRight, AnimState::Blink,
                                     AnimState::Pet0, AnimState::Pet1, AnimState::Pet2})
        {
            AppState awake = MakeState(anim);
            Animation::AnimOnSleepElapsed(awake);
            ExpectAnim(anim, awake);
        }
    }

    TEST_METHOD(AnimOnBlinkElapsed_ReturnsOnlyBlinkToIdle)
    {
        AppState blink = MakeState(AnimState::Blink);
        Animation::AnimOnBlinkElapsed(blink);
        ExpectAnim(AnimState::Idle, blink);

        for (const AnimState anim : {AnimState::PawLeft, AnimState::PawRight, AnimState::Idle,
                                     AnimState::Sleep0, AnimState::Sleep1, AnimState::Sleep2,
                                     AnimState::Sleep3, AnimState::Pet0, AnimState::Pet1,
                                     AnimState::Pet2})
        {
            AppState state = MakeState(anim);
            Animation::AnimOnBlinkElapsed(state);
            ExpectAnim(anim, state);
        }
    }

    TEST_METHOD(AnimStartPet_StartsAtPet0AndResetsIdleTicks)
    {
        for (const AnimState anim : {AnimState::Idle, AnimState::PawLeft, AnimState::Blink,
                                     AnimState::Sleep2, AnimState::Pet2})
        {
            AppState state = MakeState(anim);
            state.idleTicks = kSleepIdleTicks;
            Animation::AnimStartPet(state);
            ExpectAnim(AnimState::Pet0, state);
            Assert::AreEqual(0u, state.idleTicks);
        }
    }

    TEST_METHOD(AnimOnPetElapsed_AdvancesPhasesAndReturnsToIdle)
    {
        AppState state = MakeState(AnimState::Pet0);
        Animation::AnimOnPetElapsed(state);
        ExpectAnim(AnimState::Pet1, state);
        Animation::AnimOnPetElapsed(state);
        ExpectAnim(AnimState::Pet2, state);
        Animation::AnimOnPetElapsed(state);
        ExpectAnim(AnimState::Idle, state);

        for (const AnimState anim : {AnimState::Idle, AnimState::PawLeft, AnimState::PawRight,
                                     AnimState::Blink, AnimState::Sleep0, AnimState::Sleep1,
                                     AnimState::Sleep2, AnimState::Sleep3})
        {
            AppState other = MakeState(anim);
            Animation::AnimOnPetElapsed(other);
            ExpectAnim(anim, other);
        }
    }

    TEST_METHOD(AnimCancelPet_ReturnsOnlyPetToIdle)
    {
        for (const AnimState anim : {AnimState::Pet0, AnimState::Pet1, AnimState::Pet2})
        {
            AppState pet = MakeState(anim);
            pet.idleTicks = 7;
            Animation::AnimCancelPet(pet);
            ExpectAnim(AnimState::Idle, pet);
            Assert::AreEqual(7u, pet.idleTicks);
        }

        for (const AnimState anim : {AnimState::Idle, AnimState::PawLeft, AnimState::PawRight,
                                     AnimState::Blink, AnimState::Sleep0, AnimState::Sleep1,
                                     AnimState::Sleep2, AnimState::Sleep3})
        {
            AppState other = MakeState(anim);
            Animation::AnimCancelPet(other);
            ExpectAnim(anim, other);
        }
    }

    TEST_METHOD(AnimStartPaw_InterruptsPet)
    {
        for (const AnimState anim : {AnimState::Pet0, AnimState::Pet1, AnimState::Pet2})
        {
            AppState state = MakeState(anim, AnimState::PawLeft);
            Animation::AnimStartPaw(state);
            ExpectAnim(AnimState::PawLeft, state);
            ExpectNextPaw(AnimState::PawRight, state);
        }
    }

    TEST_METHOD(AnimOnTick_DoesNotBlinkOrSleepDuringPet)
    {
        for (const AnimState anim : {AnimState::Pet0, AnimState::Pet1, AnimState::Pet2})
        {
            AppState state = MakeState(anim);
            state.idleTicks = kSleepIdleTicks - 1;
            Animation::AnimOnTick(state);
            ExpectAnim(anim, state);
            Assert::AreEqual(kSleepIdleTicks, state.idleTicks);
        }
    }

    TEST_METHOD(AnimOnTick_DoesNothingDuringSleep)
    {
        // IDT_TICK is disarmed while asleep, but a WM_TIMER already in the queue
        // must not restructure the sleep cycle.
        for (const AnimState anim : {AnimState::Sleep0, AnimState::Sleep1, AnimState::Sleep2,
                                     AnimState::Sleep3})
        {
            AppState state = MakeState(anim);
            state.idleTicks = kSleepIdleTicks;
            Animation::AnimOnTick(state);
            ExpectAnim(anim, state);
            Assert::AreEqual(kSleepIdleTicks, state.idleTicks);
        }
    }

    TEST_METHOD(AnimFallbackToIdle_ReturnsAnyStateToIdleAndKeepsIdleTicks)
    {
        for (const AnimState anim : {AnimState::Idle, AnimState::PawLeft, AnimState::PawRight,
                                     AnimState::Blink, AnimState::Sleep0, AnimState::Sleep1,
                                     AnimState::Sleep2, AnimState::Sleep3,
                                     AnimState::Pet0, AnimState::Pet1, AnimState::Pet2})
        {
            AppState state = MakeState(anim, AnimState::PawRight);
            state.idleTicks = 9;
            Animation::AnimFallbackToIdle(state);
            ExpectAnim(AnimState::Idle, state);
            ExpectNextPaw(AnimState::PawRight, state);
            Assert::AreEqual(9u, state.idleTicks);
        }
    }
};

} // namespace BongoCatUnitTest
