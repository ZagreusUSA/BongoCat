#include "app/View.h"

#include "core/Animation.h"
#include "core/AppState.h"
#include "core/Metrics.h"
#include "core/Timing.h"
#include "platform/Placement.h"
#include "render/Renderer.h"
#include "Resource.h"
#include "platform/Settings.h"
#include "core/Skins.h"
#include "ui/Ui.h"

namespace {

// Arms a timer when required and not yet armed, recording its real state. A
// failed SetTimer stays false so the next SyncTimers retries.
bool TryArmTimer(_In_ HWND hwnd, _In_ UINT_PTR id, _In_ UINT interval, _In_ bool required,
                 _Inout_ bool& armed) noexcept
{
    if (!required || armed)
        return true;

    armed = SetTimer(hwnd, id, interval, nullptr) != 0;
    return armed;
}

// Disarms a timer when no longer required.
void DisarmTimer(_In_ HWND hwnd, _In_ UINT_PTR id, _In_ bool required,
                 _Inout_ bool& armed) noexcept
{
    if (required || !armed)
        return;

    KillTimer(hwnd, id);
    armed = false;
}

} // namespace

bool View::EnsureFrames(_Inout_ AppState& state)
{
    const int width = FrameWidth(state.dpi);
    const int height = FrameHeight(state.dpi);
    if (Renderer::Ensure(state.frames, state.skin, state.dpi, width, height))
        return true;

    // A failed skin switch keeps the frames already on screen.
    const bool current = state.frames.skin >= 0 && state.frames.dpi == state.dpi
                         && state.frames.width == width && state.frames.height == height;
    if (current || state.skin == 0)
        return false;

    // A damaged skin must not leave the cat invisible; fall back to the default.
    if (!Renderer::Ensure(state.frames, 0, state.dpi, width, height))
        return false;

    // The frames on screen are the default skin now, so the selection must say
    // so: the menu check and the next Ensure read state.skin. Nothing is written
    // here on purpose. The skins are compiled into the executable, so a failure
    // is usually transient (a new scaling), and this background fallback must not
    // replace the stored skin. Commands::ChangeSkin owns persisting a switch the
    // user asked for.
    state.skin = 0;
    return true;
}

bool View::PresentFrame(_In_ AppState& state) noexcept
{
    if (!state.visible)
        return false;

    // A failed relayout can leave the frames at another DPI or size. Presenting
    // them would resize the window back and undo the DPI change.
    if (state.frames.width != FrameWidth(state.dpi) || state.frames.height != FrameHeight(state.dpi))
        return false;

    const int sleepPhase = Animation::AnimSleepPhase(state.anim);
    const int petPhase = Animation::AnimPetPhase(state.anim);
    const Renderer::FramePixels& frame =
        sleepPhase >= 0
            ? state.frames.sleepFrames[sleepPhase]
            : (petPhase >= 0
                   ? state.frames.petFrames[petPhase]
                   : state.frames.frames[static_cast<size_t>(Animation::AnimFrame(state.anim))]);
    return Renderer::Present(state.hwnd, state.pos, frame, state.surface);
}

void View::SaveCounter(_Inout_ AppState& state) noexcept
{
    // Disarm in both branches so a redundant call never leaves a stale timer
    // armed once clicks and clicksSaved match.
    if (state.saveArmed && state.hwnd != nullptr)
        KillTimer(state.hwnd, IDT_SAVE);
    state.saveArmed = false;

    if (state.clicks == state.clicksSaved)
        return;

    Settings::SaveCounter(state.clicks);
    state.clicksSaved = state.clicks;
}

void View::SavePosition(_Inout_ AppState& state) noexcept
{
    if (state.posSavedKnown && state.posSaved.x == state.desiredPos.x
        && state.posSaved.y == state.desiredPos.y)
    {
        return;
    }

    Settings::SavePosition(state.desiredPos);
    state.posSaved = state.desiredPos;
    state.posSavedKnown = true;
}

bool View::SyncTimers(_Inout_ AppState& state) noexcept
{
    const TimerSet required = Animation::AnimRequiredTimers(state.visible, state.anim);

    // Arm before disarm: a failed SetTimer must not remove a timer that is still
    // keeping the animation alive (for example IDT_TICK when Sleep0 fails).
    // IDT_TICK is periodic: restarting it on every input would shift the blink
    // grid, so it is only started once and stopped when the cat hides or sleeps.
    bool ok = true;
    ok &= TryArmTimer(state.hwnd, IDT_TICK, kTickIntervalMs, required.tick, state.timers.tick);
    ok &= TryArmTimer(state.hwnd, IDT_PAW, kFrameDurationMs, required.paw, state.timers.paw);
    ok &= TryArmTimer(state.hwnd, IDT_BLINK_FRAME, kFrameDurationMs, required.blinkFrame, state.timers.blinkFrame);
    ok &= TryArmTimer(state.hwnd, IDT_SLEEP, kSleepIntervalMs, required.sleep, state.timers.sleep);
    ok &= TryArmTimer(state.hwnd, IDT_PET, kPetIntervalMs, required.pet, state.timers.pet);

    // Leave existing timers untouched on failure so ApplyTransition can fall back
    // without killing and restarting IDT_TICK (which would reset the blink grid).
    if (!ok)
        return false;

    DisarmTimer(state.hwnd, IDT_TICK, required.tick, state.timers.tick);
    DisarmTimer(state.hwnd, IDT_PAW, required.paw, state.timers.paw);
    DisarmTimer(state.hwnd, IDT_BLINK_FRAME, required.blinkFrame, state.timers.blinkFrame);
    DisarmTimer(state.hwnd, IDT_SLEEP, required.sleep, state.timers.sleep);
    DisarmTimer(state.hwnd, IDT_PET, required.pet, state.timers.pet);
    return true;
}

void View::ApplyTransition(_Inout_ AppState& state, _In_ Transition transition) noexcept
{
    const AnimState previous = state.anim;
    transition(state);
    if (!SyncTimers(state))
    {
        // A required timer could not be armed: an awake, static cat is better
        // than one frozen in a sleep/paw/pet frame that nothing will advance.
        Animation::AnimFallbackToIdle(state);
        SyncTimers(state);
    }
    if (state.anim != previous)
        PresentFrame(state);
}

void View::StartPaw(_Inout_ AppState& state)
{
    const AnimState previous = state.anim;
    Animation::AnimStartPaw(state);

    // Restart the frame timer so a new paw survives a full frame duration. If it
    // cannot be armed, returning to Idle is better than freezing the paw.
    if (SetTimer(state.hwnd, IDT_PAW, kFrameDurationMs, nullptr) != 0)
    {
        state.timers.paw = true;
    }
    else
    {
        KillTimer(state.hwnd, IDT_PAW);
        state.timers.paw = false;
        Animation::AnimOnPawElapsed(state);
    }

    SyncTimers(state);
    if (state.anim != previous)
        PresentFrame(state);
}

void View::StartPet(_Inout_ AppState& state) noexcept
{
    const AnimState previous = state.anim;
    Animation::AnimStartPet(state);

    // Restart the pet timer so repeated clicks replay the full rising heart.
    // If it cannot be armed, returning to Idle is better than freezing Pet0.
    if (SetTimer(state.hwnd, IDT_PET, kPetIntervalMs, nullptr) != 0)
    {
        state.timers.pet = true;
    }
    else
    {
        KillTimer(state.hwnd, IDT_PET);
        state.timers.pet = false;
        Animation::AnimCancelPet(state);
    }

    SyncTimers(state);
    if (state.anim != previous)
        PresentFrame(state);
}

void View::Relayout(_Inout_ AppState& state)
{
    EnsureFrames(state);
    Placement::Pin(state, false);
    // When visible, UpdateLayeredWindow commits the new position and size in
    // one call. Fall back to SetWindowPos when hidden or if PresentFrame fails,
    // so the window rect still matches the new DPI and pinned position.
    if (!PresentFrame(state))
    {
        SetWindowPos(state.hwnd, nullptr, state.pos.x, state.pos.y,
                     FrameWidth(state.dpi), FrameHeight(state.dpi),
                     SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

void View::HandleInput(_Inout_ AppState& state)
{
    // At most one balloon per message, even when several thresholds were crossed.
    // A hidden cat defers the toast so it does not interrupt a fullscreen app.
    if (CrossedThreshold(state.clicksSeen, state.clicks))
    {
        if (!state.visible)
            state.unlockBalloonPending = true;
        else if (!Ui::ShowBalloon(state.hwnd, IDS_NEW_SKIN))
            state.unlockBalloonPending = true;
    }
    state.clicksSeen = state.clicks;

    // A queued message may arrive after the cat was hidden; it must not animate
    // an invisible cat.
    if (state.visible)
        StartPaw(state);
}
