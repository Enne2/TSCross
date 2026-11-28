/*******************************************************************************
 *                                O P E N T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/

#include "always.h"

#include "debugfps.h"

#include "_convert.h"
#include "_font.h"
#include "dbgprint.h"
#include "font.h"
#include "gametime.h"
#include "surface.h"

#include <chrono>
#include <cstdlib>
#include <cstdio>


namespace
{
	/// <summary>
	/// Frames are counted over a sliding window rather than over one whole second, so the
	/// readout answers within half a second of the scene changing.
	/// </summary>
	constexpr double WINDOW_SECONDS = 0.5;

	/// <summary>
	/// The longest a single frame may be recorded as. A stall of several seconds would otherwise
	/// dominate the average long after it ended, which reads worse than the number it replaces.
	/// </summary>
	constexpr double MAX_FRAME_SECONDS = 1.0;

	/// <summary>
	/// The present path runs faster than a millisecond per frame on an unpaced menu, so the
	/// clock has to be finer than the one the game logic uses.
	/// </summary>
	double Now_Seconds(void)
	{
		using Clock = std::chrono::steady_clock;
		static Clock::time_point const start = Clock::now();
		return(std::chrono::duration<double>(Clock::now() - start).count());
	}

	bool Read_Enabled(void)
	{
		char const * value = std::getenv("OPENTS_FPS");
		return(value != nullptr && *value != '\0' && *value != '0');
	}

	/// <summary>
	/// The frame times of the current window, in milliseconds, oldest first.
	/// </summary>
	double FrameTimes[64];
	unsigned FrameTimeCount = 0;
	unsigned FrameTimeNext = 0;
	double LastFrameTime = 0.0;

	double WindowStart = 0.0;

	/// <summary>
	/// What the last window produced, kept so the readout holds a steady value between windows
	/// instead of flickering with every frame.
	/// </summary>
	double ReportedFPS = 0.0;
	double ReportedMilliseconds = 0.0;

	bool DrawWarned = false;
}


bool DebugFPS::Enabled(void)
{
	static bool const enabled = Read_Enabled();
	return(enabled);
}


void DebugFPS::Frame(void)
{
	if (!Enabled()) {
		return;
	}

	double const now = Now_Seconds();

	if (WindowStart == 0.0) {
		WindowStart = now;
		LastFrameTime = now;
		return;
	}

	double elapsed = now - LastFrameTime;
	LastFrameTime = now;
	if (elapsed <= 0.0) {
		elapsed = 0.000001;
	}
	if (elapsed > MAX_FRAME_SECONDS) {
		elapsed = MAX_FRAME_SECONDS;
	}

	// A ring of the most recent frames, so a window boundary costs nothing at all.
	FrameTimes[FrameTimeNext] = elapsed;
	FrameTimeNext = (FrameTimeNext + 1) % (sizeof(FrameTimes) / sizeof(FrameTimes[0]));
	if (FrameTimeCount < sizeof(FrameTimes) / sizeof(FrameTimes[0])) {
		FrameTimeCount++;
	}

	if ((now - WindowStart) >= WINDOW_SECONDS && FrameTimeCount > 0) {
		double total = 0.0;
		for (unsigned index = 0; index < FrameTimeCount; index++) {
			total += FrameTimes[index];
		}
		double const average = total / (double)FrameTimeCount;
		ReportedMilliseconds = average * 1000.0;
		ReportedFPS = average > 0.0 ? 1.0 / average : 0.0;
		WindowStart = now;
	}
}


void DebugFPS::Draw(Surface & surface)
{
	if (!Enabled() || ReportedFPS <= 0.0) {
		return;
	}

	/*
	 * The readout is drawn with the engine's own bitmap font through the plain palette
	 * conversion rather than through a colour scheme: it has to work on the menu screens too,
	 * where no scheme is loaded yet, and a debug number does not need a themed colour.
	 */
	FontClass * font = EditorFont;
	ConvertClass * drawer = NormalDrawer;
	if (font == NULL || drawer == NULL) {
		if (!DrawWarned) {
			DrawWarned = true;
			DebugString("[FPS] the font or the palette converter is not ready, so the readout stays blank\n");
		}
		return;
	}

	char text[64];
	std::snprintf(text, sizeof(text), "FPS %.1f  %.1f ms", ReportedFPS, ReportedMilliseconds);

	Rect const rect = surface.Get_Rect();
	font->Print(text, surface, rect, Point2D(rect.X + 2, rect.Y + 1), *drawer);
}
