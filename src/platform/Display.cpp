#include "platform/Display.h"

#include "core/AppState.h"
#include "platform/Drag.h"
#include "platform/Fullscreen.h"
#include "platform/Placement.h"
#include "app/View.h"

void Display::OnDpiChanged(_Inout_ AppState& state, _In_ WPARAM wParam, _In_ LPARAM lParam)
{
    // Crossing to a monitor with another scaling moves and rescales the cat
    // while the button may still be down. The suggested rectangle is where the
    // OS wants the cat now; it becomes the new wish only during a real drag,
    // because Windows sends this message for its own moves as well.
    const auto* suggested = reinterpret_cast<const RECT*>(lParam);
    if (suggested == nullptr)
        return;
    Placement::AdoptSuggested(state, POINT{suggested->left, suggested->top});
    const int dpi = LOWORD(wParam);
    if (dpi > 0)
        state.dpi = dpi;
    View::Relayout(state);

    // The capture survives the DPI change, so a running drag must not end here.
    // Re-anchor it on the position Relayout settled on (Pin may have clamped it)
    // and the gesture continues from under the cursor instead of snapping back
    // to where it was picked up.
    POINT cursor{};
    GetCursorPos(&cursor);
    Drag::Reanchor(state, cursor);

    Fullscreen::RequestCheck(state);
}

void Display::OnDisplayChanged(_Inout_ AppState& state, _In_ UINT message, _In_ WPARAM wParam)
{
    // Resolution or work-area changes may leave the cat outside the monitor.
    // Only WM_DISPLAYCHANGE and SPI_SETWORKAREA matter here; other setting
    // changes (theme, sound) are ignored. Presentation mode is handled by the
    // session-wide QUNS state in the fullscreen check.
    if (message != WM_DISPLAYCHANGE && wParam != SPI_SETWORKAREA)
        return;

    Drag::Cancel(state);
    // Re-derive the displayed position from the user's wish: a game that
    // changes the resolution must not move the cat permanently.
    state.pos = state.desiredPos;

    const int dpi = GetDpiForWindow(state.hwnd);
    if (dpi > 0 && dpi != state.dpi)
    {
        state.dpi = dpi;
        View::Relayout(state);
    }
    else
    {
        Placement::Pin(state, false);
        // UpdateLayeredWindow commits both the frame and the pinned position;
        // fall back to SetWindowPos when hidden or if presentation fails.
        if (!View::PresentFrame(state))
        {
            SetWindowPos(state.hwnd, nullptr, state.pos.x, state.pos.y, 0, 0,
                         SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }

    Fullscreen::RequestCheck(state);
}
