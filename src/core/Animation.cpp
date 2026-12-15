#include "core/Animation.h"

#include "core/AppState.h"
#include "core/Timing.h"

namespace {

bool IsPaw(_In_ AnimState anim) noexcept
{
    return anim == AnimState::PawLeft || anim == AnimState::PawRight;
}

AnimState OtherPaw(_In_ AnimState anim) noexcept
{
    return anim == AnimState::PawLeft ? AnimState::PawRight : AnimState::PawLeft;
}

} // namespace

bool Animation::AnimIsSleep(_In_ AnimState anim) noexcept
{
    return anim == AnimState::Sleep0 || anim == AnimState::Sleep1
           || anim == AnimState::Sleep2 || anim == AnimState::Sleep3;
}

int Animation::AnimSleepPhase(_In_ AnimState anim) noexcept
{
    switch (anim)
    {
    case AnimState::Sleep1:
        return 0;
    case AnimState::Sleep2:
        return 1;
    case AnimState::Sleep3:
        return 2;
    default:
        return -1;
    }
}

bool Animation::AnimIsPet(_In_ AnimState anim) noexcept
{
    return anim == AnimState::Pet0 || anim == AnimState::Pet1 || anim == AnimState::Pet2;
}

int Animation::AnimPetPhase(_In_ AnimState anim) noexcept
{
    switch (anim)
    {
    case AnimState::Pet0:
        return 0;
    case AnimState::Pet1:
        return 1;
    case AnimState::Pet2:
        return 2;
    default:
        return -1;
    }
}

Frame Animation::AnimFrame(_In_ AnimState anim) noexcept
{
    switch (anim)
    {
    case AnimState::PawLeft:
        return Frame::Left;
    case AnimState::PawRight:
        return Frame::Right;
    case AnimState::Blink:
    case AnimState::Sleep0:
    case AnimState::Sleep1:
    case AnimState::Sleep2:
    case AnimState::Sleep3:
    case AnimState::Pet0:
    case AnimState::Pet1:
    case AnimState::Pet2:
        return Frame::Blink;
    case AnimState::Idle:
    default:
        return Frame::Rest;
    }
}

TimerSet Animation::AnimRequiredTimers(_In_ bool visible, _In_ AnimState anim) noexcept
{
    TimerSet timers{};
    if (!visible)
        return timers;

    if (AnimIsSleep(anim))
    {
        timers.sleep = true;
        return timers;
    }

    timers.tick = true;
    timers.paw = IsPaw(anim);
    timers.blinkFrame = anim == AnimState::Blink;
    timers.pet = AnimIsPet(anim);
    return timers;
}

void Animation::AnimShow(_Inout_ AppState& state) noexcept
{
    state.anim = AnimState::Idle;
    state.idleTicks = 0;
}

void Animation::AnimHide(_Inout_ AppState& state) noexcept
{
    state.anim = AnimState::Idle;
    state.idleTicks = 0;
}

void Animation::AnimStartPaw(_Inout_ AppState& state) noexcept
{
    // `nextPaw` is always PawLeft or PawRight; the other paw plays next time.
    state.anim = state.nextPaw;
    state.nextPaw = OtherPaw(state.nextPaw);
    state.idleTicks = 0;
}

void Animation::AnimWake(_Inout_ AppState& state) noexcept
{
    state.idleTicks = 0;
    if (AnimIsSleep(state.anim))
        state.anim = AnimState::Idle;
}

void Animation::AnimOnPawElapsed(_Inout_ AppState& state) noexcept
{
    if (IsPaw(state.anim))
        state.anim = AnimState::Idle;
}

void Animation::AnimOnTick(_Inout_ AppState& state) noexcept
{
    if (AnimIsSleep(state.anim))
        return;

    if (state.idleTicks < kSleepIdleTicks)
        ++state.idleTicks;

    if (state.idleTicks >= kSleepIdleTicks
        && (state.anim == AnimState::Idle || state.anim == AnimState::Blink))
    {
        state.anim = AnimState::Sleep0;
        return;
    }

    if (state.anim == AnimState::Idle)
        state.anim = AnimState::Blink;
}

void Animation::AnimOnBlinkElapsed(_Inout_ AppState& state) noexcept
{
    if (state.anim == AnimState::Blink)
        state.anim = AnimState::Idle;
}

void Animation::AnimOnSleepElapsed(_Inout_ AppState& state) noexcept
{
    switch (state.anim)
    {
    case AnimState::Sleep0:
        state.anim = AnimState::Sleep1;
        break;
    case AnimState::Sleep1:
        state.anim = AnimState::Sleep2;
        break;
    case AnimState::Sleep2:
        state.anim = AnimState::Sleep3;
        break;
    case AnimState::Sleep3:
        state.anim = AnimState::Sleep0;
        break;
    default:
        break;
    }
}

void Animation::AnimStartPet(_Inout_ AppState& state) noexcept
{
    state.anim = AnimState::Pet0;
    state.idleTicks = 0;
}

void Animation::AnimOnPetElapsed(_Inout_ AppState& state) noexcept
{
    switch (state.anim)
    {
    case AnimState::Pet0:
        state.anim = AnimState::Pet1;
        break;
    case AnimState::Pet1:
        state.anim = AnimState::Pet2;
        break;
    case AnimState::Pet2:
        state.anim = AnimState::Idle;
        break;
    default:
        break;
    }
}

void Animation::AnimCancelPet(_Inout_ AppState& state) noexcept
{
    if (AnimIsPet(state.anim))
        state.anim = AnimState::Idle;
}

void Animation::AnimFallbackToIdle(_Inout_ AppState& state) noexcept
{
    state.anim = AnimState::Idle;
}
