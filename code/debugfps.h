/*******************************************************************************
 *                                O P E N T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/

#pragma once

class Surface;


/// <summary>
/// A frame rate readout drawn over the game, for measuring how a machine and a renderer
/// actually perform. It is compiled in and off unless OPENTS_FPS is set in the environment,
/// so nothing changes for a player who does not ask for it.
/// </summary>
namespace DebugFPS
{
	/// <summary>
	/// Is the readout switched on for this run?
	/// </summary>
	bool Enabled(void);

	/// <summary>
	/// Counts one presented frame. Called once per present, before the surface is uploaded.
	/// </summary>
	void Frame(void);

	/// <summary>
	/// Draws the readout into the game's visible surface, so it lands on the frame that is about
	/// to be presented rather than needing a second pass over the overlay.
	/// </summary>
	void Draw(Surface & surface);
}
