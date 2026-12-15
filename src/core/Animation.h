#pragma once

#include <sal.h>

#include "core/Types.h"

struct AppState;

// Animation FSM: transitions change only `anim`, `nextPaw` and `idleTicks`.
// The App keeps the window timers equal to AnimRequiredTimers after every
// transition.
namespace Animation {

// True when the animation state is one of the sleep phases.
bool AnimIsSleep(_In_ AnimState anim) noexcept;

// Zero-based sleep overlay phase (0..2 for Sleep1..Sleep3), or -1 when awake
// or in Sleep0 (plain Blink frame with no Z overlay).
int AnimSleepPhase(_In_ AnimState anim) noexcept;

// True when the animation state is one of the pet phases.
bool AnimIsPet(_In_ AnimState anim) noexcept;

// Zero-based pet overlay phase (0..2 for Pet0..Pet2), or -1 otherwise.
int AnimPetPhase(_In_ AnimState anim) noexcept;

// Frame shown for an animation state:
// Idle -> Rest, PawLeft -> Left, PawRight -> Right, Blink / Sleep* / Pet* -> Blink.
Frame AnimFrame(_In_ AnimState anim) noexcept;

// Timers that must be armed for the given visibility and animation state.
TimerSet AnimRequiredTimers(_In_ bool visible, _In_ AnimState anim) noexcept;

// Visibility transitions reset the animation to Idle and clear `idleTicks`.
void AnimShow(_Inout_ AppState& state) noexcept;
void AnimHide(_Inout_ AppState& state) noexcept;

// Input: wakes from sleep, clears `idleTicks`, plays `nextPaw` and flips it.
// A new paw interrupts the current frame, including Blink; there is no queue.
void AnimStartPaw(_Inout_ AppState& state) noexcept;

// Non-drumming user activity (e.g. dragging): clears `idleTicks` and wakes from
// sleep to Idle without interrupting an active paw or blink frame.
void AnimWake(_Inout_ AppState& state) noexcept;

// IDT_PAW elapsed: a paw frame returns to Idle.
void AnimOnPawElapsed(_Inout_ AppState& state) noexcept;

// IDT_TICK: advances `idleTicks`; enters Sleep0 once kSleepIdleTicks is reached,
// otherwise blinks from Idle so input never shifts the blink grid.
void AnimOnTick(_Inout_ AppState& state) noexcept;

// IDT_BLINK_FRAME elapsed: a blink frame returns to Idle.
void AnimOnBlinkElapsed(_Inout_ AppState& state) noexcept;

// IDT_SLEEP elapsed: cycles Sleep0 (blink) -> Sleep1 (z) -> Sleep2 (zz) -> Sleep3 (zzz) -> Sleep0.
void AnimOnSleepElapsed(_Inout_ AppState& state) noexcept;

// Click on the cat without dragging: wakes from sleep, clears `idleTicks`, and
// plays the rising-heart pet animation starting at Pet0.
void AnimStartPet(_Inout_ AppState& state) noexcept;

// IDT_PET elapsed: advances Pet0 -> Pet1 -> Pet2 -> Idle.
void AnimOnPetElapsed(_Inout_ AppState& state) noexcept;

// The pet cannot run (IDT_PET could not be armed): a running pet ends at once,
// leaving any other state untouched.
void AnimCancelPet(_Inout_ AppState& state) noexcept;

// A required animation timer could not be armed: return to Idle while keeping
// `idleTicks` and `nextPaw` untouched so the blink/sleep schedule retries.
void AnimFallbackToIdle(_Inout_ AppState& state) noexcept;

} // namespace Animation
