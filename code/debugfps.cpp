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

#include "dbgprint.h"
#include "dialog.h"
#include "gametime.h"
#include "scheme.h"
#include "surface.h"

#include <cstdlib>
#include <cstdio>


namespace
{
	/// <summary>
	/// Frames are counted over a sliding window rather than over one whole second, so the
	/// readout answers within a third of a second of the scene changing.
	/// </summary>
	constexpr unsigned WINDOW_MILLISECONDS = 500;

	/// <summary>
	/// The slowest a frame may be reported as. A stall of several seconds would otherwise be
	/// printed as a fraction of a frame rate, which reads worse than the number it replaces.
	/// </summary>
	constexpr unsigned MAX_FRAME_MILLISECONDS = 1000;

	bool Read_Enabled(void)
	{
		char const * value = std::getenv("OPENTS_FPS");
		return(value != nullptr && *value != '\0' && *value != '0');
	}

	/// <summary>
	/// The frame times of the current window, in milliseconds, oldest first.
	/// </summary>
	unsigned FrameTimes[64];
	unsigned FrameTimeCount = 0;
	unsigned FrameTimeNext = 0;
	unsigned LastFrameTime = 0;

	unsigned WindowStart = 0;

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

	unsigned const now = Get_Game_Time();

	if (WindowStart == 0) {
		WindowStart = now;
		LastFrameTime = now;
		return;
	}

	unsigned elapsed = now - LastFrameTime;
	LastFrameTime = now;
	if (elapsed == 0) {
		elapsed = 1;
	}
	if (elapsed > MAX_FRAME_MILLISECONDS) {
		elapsed = MAX_FRAME_MILLISECONDS;
	}

	// A ring of the most recent frames, so a window boundary costs nothing at all.
	FrameTimes[FrameTimeNext] = elapsed;
	FrameTimeNext = (FrameTimeNext + 1) % (sizeof(FrameTimes) / sizeof(FrameTimes[0]));
	if (FrameTimeCount < sizeof(FrameTimes) / sizeof(FrameTimes[0])) {
		FrameTimeCount++;
	}

	unsigned const window = now - WindowStart;
	if (window >= WINDOW_MILLISECONDS && FrameTimeCount > 0) {
		unsigned total = 0;
		for (unsigned index = 0; index < FrameTimeCount; index++) {
			total += FrameTimes[index];
		}
		double const average = (double)total / (double)FrameTimeCount;
		ReportedMilliseconds = average;
		ReportedFPS = average > 0.0 ? 1000.0 / average : 0.0;
		WindowStart = now;
	}
}


void DebugFPS::Draw(Surface & surface)
{
	if (!Enabled() || ReportedFPS <= 0.0) {
		return;
	}

	ColorScheme * scheme = Fetch_Scheme_By_Name("Green");
	if (scheme == NULL) {
		scheme = Fetch_Scheme_By_Name("Yellow");
	}
	if (scheme == NULL) {
		if (!DrawWarned) {
			DrawWarned = true;
			DebugString("[FPS] no colour scheme is loaded yet, so the readout stays blank\n");
		}
		return;
	}

	char text[64];
	std::snprintf(text, sizeof(text), "FPS %.1f  %.1f ms", ReportedFPS, ReportedMilliseconds);

	Rect const rect = surface.Get_Rect();
	Fancy_Text_Print(text, surface, rect, Point2D(rect.X + 2, rect.Y + 1), scheme, TBLACK,
			(TextPrintType)(TPF_EFNT | TPF_NOSHADOW), text);
}
