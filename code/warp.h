/*******************************************************************************
 *                                O P E N T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/

#pragma once


/// <summary>
/// Jumps straight to the part of the game being debugged, skipping the front end.
/// This is a development aid, not a player feature: it takes one switch instead of a session of
/// clicking through menus and briefings to reach the state a report is about.
///
///   -WARP=MISSION:&lt;map&gt;    start that scenario, no menu, no briefing
///   -WARP=LOADSAVE:&lt;file&gt;   load that saved game and play it
///   -WARP=LIST             list the scenarios and saved games this install offers, then exit
///   -WARP=AUDIT            report the trigger chains once a scenario runs
///
/// A relative map or save name is taken from the game's folders, so a name alone works.
/// </summary>
namespace Warp
{
	/// <summary>
	/// Reads one -WARP= switch. Called from the command line parser for each argument.
	/// </summary>
	void Parse(char const * argument);

	/// <summary>
	/// Was a warp asked for on the command line?
	/// </summary>
	bool Is_Requested(void);

	/// <summary>
	/// Does the warp start a game itself? Such a run skips the front end and its movies.
	/// </summary>
	bool Replaces_Menu(void);

	/// <summary>
	/// Carries out what the switch asked for, once the front end would otherwise be entered.
	/// </summary>
	/// <param name="gameloaded">Set when a saved game is now loaded and the start-up path must
	/// not load a scenario of its own.</param>
	/// <returns>bool; Can the game go on? False ends the process, as a refusal does.</returns>
	bool Apply(bool & gameloaded);

	/// <summary>
	/// Was -WARP=AUDIT given? It adds a report of the trigger chains to whatever the run does.
	/// </summary>
	bool Is_Audit_Requested(void);

	/// <summary>
	/// Reports the trigger chains of the running scenario and how many triggers lost their
	/// type across a load. Called once play begins, when AUDIT was asked for.
	/// </summary>
	void Audit_Triggers(void);
}
