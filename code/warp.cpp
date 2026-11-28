/*******************************************************************************
 *                                O P E N T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2026 OpenTS contributors
 *
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/

#include "always.h"

#include "warp.h"

#include "dbgprint.h"
#include "gamedirs.h"
#include "globals.h"
#include "saveload.h"
#include "tag.h"
#include "trigger.h"

#include <cstring>

#include "vector.h"
#include "gadget.h"
#include "sidebar.h"
#include "_map.h"
#include <string>


namespace
{
	enum WarpKind {
		WARP_NONE,
		WARP_MISSION,
		WARP_LOAD_SAVE,
		WARP_LIST
	};

	WarpKind Request = WARP_NONE;
	std::string RequestArgument;
	bool AuditRequested = false;
	bool ReplacesMenu = false;
}


void Warp::Parse(char const * argument)
{
	if (argument == nullptr) {
		return;
	}

	char const * const mission = "-WARP=MISSION:";
	char const * const load_save = "-WARP=LOADSAVE:";

	if (strnicmp(argument, mission, strlen(mission)) == 0) {
		char const * name = argument + strlen(mission);
		if (*name != '\0') {
			// The engine already has a debug path that starts a named scenario and skips the
			// menus; this switch is what gives it a name.
			strncpy(Debug_ScenarioName, name, DEBUG_SCENARIO_NAME_MAX - 1);
			Debug_ScenarioName[DEBUG_SCENARIO_NAME_MAX - 1] = '\0';
			Debug_ForceScenario = true;
			ReplacesMenu = true;
			Request = WARP_MISSION;
			RequestArgument = name;
			DebugString("[Warp] starting the scenario %s directly.\n", name);
		}
		return;
	}

	if (strnicmp(argument, load_save, strlen(load_save)) == 0) {
		char const * name = argument + strlen(load_save);
		if (*name != '\0') {
			ReplacesMenu = true;
			Request = WARP_LOAD_SAVE;
			RequestArgument = name;
			DebugString("[Warp] will load the saved game %s.\n", name);
		}
		return;
	}

	if (stricmp(argument, "-WARP=AUDIT") == 0) {
		AuditRequested = true;
		DebugString("[Warp] the trigger chains will be reported once a scenario runs.\n");
		return;
	}

	if (stricmp(argument, "-WARP=LIST") == 0) {
		Request = WARP_LIST;
		DebugString("[Warp] listing the scenarios and saved games.\n");
		return;
	}

	DebugString("[Warp] %s is not a warp this build knows.\n", argument);
}


bool Warp::Is_Requested(void)
{
	return(Request != WARP_NONE);
}


/// <summary>
/// Does the warp start a game itself? A run like that skips the front end and its movies.
/// </summary>
bool Warp::Replaces_Menu(void)
{
	return(ReplacesMenu);
}


/// <summary>
/// Lists what a switch could name, so a run does not need a guess.
/// </summary>
static void List_Scenarios_And_Saves(void)
{
	std::vector<std::string> maps = Search_Files("*.map");
	DebugString("[Warp] %d scenarios:\n", (int)maps.size());
	for (std::string const & name : maps) {
		DebugString("  %s\n", name.c_str());
	}

	std::vector<std::string> saves = Search_Files("*.sav");
	std::string const folder = Saved_Game_Name("");
	DebugString("[Warp] saved games in %s:\n", folder.c_str());
	for (std::string const & name : saves) {
		DebugString("  %s\n", name.c_str());
	}
}


bool Warp::Is_Audit_Requested(void)
{
	return(AuditRequested);
}


/// <summary>
/// Reports triggers whose type did not survive a load, which is what a tied chain would walk
/// through and dereference. Called once the scenario is running.
/// </summary>
void Warp::Audit_Triggers(void)
{
	int tags = Tags.Count();
	int triggers = 0;
	int untyped = 0;
	int linked = 0;

	for (int index = 0; index < tags; index++) {
		TagClass * tag = Tags[index];
		if (tag == NULL) continue;
		for (TriggerClass * tp = tag->Trigger; tp != NULL; tp = tp->LinkedTo) {
			triggers++;
			if (tp->LinkedTo != NULL) linked++;
			if (tp->Class == NULL) untyped++;
		}
	}

	DebugString("[Warp] AUDIT: %d tags, %d triggers, %d in chains, %d without a type.\n",
		tags, triggers, linked, untyped);

	/*
	 * The build strip's tooltips go through the same paths as the money text, so they are
	 * reported here: a price that changes between two reads is a pointer into a shared cache,
	 * not a formatting problem.
	 */
	for (int slot = 0; slot < 8; slot++) {
		for (int pass = 0; pass < 2; pass++) {
			char const * tip = Map.Help_Text(SidebarClass::GADGET_CAMEO + slot);
			DebugString("[Warp] cameo %d tip %d: %s\n", slot, pass, tip != NULL ? tip : "(none)");
		}
	}
}


bool Warp::Apply(bool & gameloaded)
{
	/*
	 * A warp is used once. Leaving the request standing would apply it again the next time the
	 * front end is entered, which is exactly when a match ends: the game would reload the save
	 * and look like it had restarted itself.
	 */
	WarpKind const request = Request;
	Request = WARP_NONE;
	std::string const argument = RequestArgument;
	RequestArgument.clear();

	switch (request) {
		case WARP_LIST:
			List_Scenarios_And_Saves();
			return(false);

		case WARP_LOAD_SAVE: {
			// Load_Game names the file inside the saved games folder itself, so it takes the
			// bare name the save dialog hands it.
			std::string const path = Saved_Game_Name(argument.c_str());
			DebugString("[Warp] loading %s.\n", path.c_str());
			if (!Load_Game(argument.c_str())) {
				DebugString("[Warp] the saved game %s could not be loaded.\n", path.c_str());
				return(false);
			}
			gameloaded = true;
			return(true);
		}

		case WARP_MISSION:
			// Debug_ForceScenario already steers Select_Game at this scenario; nothing to load
			// here. The briefing is skipped because a warp is meant to land in play.
			gameloaded = false;
			return(true);

		default:
			return(true);
	}
}
