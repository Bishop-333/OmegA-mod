/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Quake III Arena source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/
//
// cg_scoreboard -- draw the scoreboard on top of the game screen
#include "cg_local.h"

#define SCOREBOARD_X ( 0 )

#define SB_HEADER 86
#define SB_TOP ( SB_HEADER + 32 )

// Where the status bar starts, so we don't overwrite it
#define SB_STATUSBAR 420

#define SB_NORMAL_HEIGHT 40
#define SB_INTER_HEIGHT 23 // interleaved height

#define SB_MAXCLIENTS_NORMAL ( ( SB_STATUSBAR - SB_TOP ) / SB_NORMAL_HEIGHT )
#define SB_MAXCLIENTS_INTER ( ( SB_STATUSBAR - SB_TOP ) / SB_INTER_HEIGHT - 1 )

// Normal
#define SB_BOTICON_X ( SCOREBOARD_X - 10 )
#define SB_HEAD_X ( SCOREBOARD_X + 12 )

#define SB_SCORELINE_X 28

#define SB_RATING_WIDTH ( 6 * BIGCHAR_WIDTH )                 // width 6
#define SB_SCORE_X ( SB_SCORELINE_X + 7 * BIGCHAR_WIDTH )     // width 5
#define SB_TIME_X ( SB_SCORELINE_X + 12 * BIGCHAR_WIDTH )     // width 5
#define SB_NAME_X ( SB_SCORELINE_X + 17 * BIGCHAR_WIDTH )     // width 12
#define SB_ACCURACY_X ( SB_SCORELINE_X + 29 * BIGCHAR_WIDTH ) // width 4
#define SB_RATIO_X ( SB_SCORELINE_X + 33 * BIGCHAR_WIDTH )    // width 4
#define SB_PING_X ( SB_SCORELINE_X + 37 * BIGCHAR_WIDTH )     // width 4

// Old
#define SB_OLD_INTER_HEIGHT 16
#define SB_OLD_MAXCLIENTS_INTER ( ( SB_STATUSBAR - SB_TOP ) / SB_OLD_INTER_HEIGHT - 1 )

#define SB_OLD_BOTICON_X ( SCOREBOARD_X + 32 )
#define SB_OLD_HEAD_X ( SCOREBOARD_X + 64 )

#define SB_OLD_SCORELINE_X 112

#define SB_OLD_SCORE_X ( SB_OLD_SCORELINE_X + BIGCHAR_WIDTH )         // width 6
#define SB_OLD_PING_X ( SB_OLD_SCORELINE_X + 12 * BIGCHAR_WIDTH + 8 ) // width 5
#define SB_OLD_TIME_X ( SB_OLD_SCORELINE_X + 17 * BIGCHAR_WIDTH + 8 ) // width 5
#define SB_OLD_NAME_X ( SB_OLD_SCORELINE_X + 22 * BIGCHAR_WIDTH )     // width 15

// The new and improved score board
//
// In cases where the number of clients is high, the score board heads are interleaved
// here's the layout

//
//	0   32   80  112  144   240  320  400   <-- pixel position
//	bot head bot head score ping time name
//
// wins/losses are drawn on bot icon now

static qboolean localClient; // true if local client has been displayed

/*
=================
CG_DrawOldClientScore
=================
 */
static void CG_DrawOldClientScore( int y, score_t *score, float *color, float fade, qboolean largeFormat ) {
	char string[1024];
	vec3_t headAngles;
	clientInfo_t *ci;
	int iconx, headx;

	if ( score->client < 0 || score->client >= cgs.maxclients ) {
		Com_Printf( "Bad score->client: %i\n", score->client );
		return;
	}

	ci = &cgs.clientinfo[score->client];

	iconx = SB_OLD_BOTICON_X + ( SB_RATING_WIDTH / 2 );
	headx = SB_OLD_HEAD_X + ( SB_RATING_WIDTH / 2 );

	// draw the handicap or bot skill marker (unless player has flag)
	if ( ci->powerups & ( 1 << PW_NEUTRALFLAG ) ) {
		if ( largeFormat ) {
			CG_DrawFlagModel( iconx, y - ( 32 - BIGCHAR_HEIGHT ) / 2, 32, 32, TEAM_FREE, qfalse );
		} else {
			CG_DrawFlagModel( iconx, y, 16, 16, TEAM_FREE, qfalse );
		}
	} else if ( ci->powerups & ( 1 << PW_REDFLAG ) ) {
		if ( largeFormat ) {
			CG_DrawFlagModel( iconx, y - ( 32 - BIGCHAR_HEIGHT ) / 2, 32, 32, TEAM_RED, qfalse );
		} else {
			CG_DrawFlagModel( iconx, y, 16, 16, TEAM_RED, qfalse );
		}
	} else if ( ci->powerups & ( 1 << PW_BLUEFLAG ) ) {
		if ( largeFormat ) {
			CG_DrawFlagModel( iconx, y - ( 32 - BIGCHAR_HEIGHT ) / 2, 32, 32, TEAM_BLUE, qfalse );
		} else {
			CG_DrawFlagModel( iconx, y, 16, 16, TEAM_BLUE, qfalse );
		}
	} else {
		if ( ci->botSkill > 0 && ci->botSkill <= 5 ) {
			if ( cg_drawIcons.integer ) {
				if ( largeFormat ) {
					CG_DrawPic( iconx, y - ( 32 - BIGCHAR_HEIGHT ) / 2, 32, 32, cgs.media.botSkillShaders[ci->botSkill - 1] );
				} else {
					CG_DrawPic( iconx, y, 16, 16, cgs.media.botSkillShaders[ci->botSkill - 1] );
				}
			}
		} else if ( ci->handicap < 100 ) {
			Com_sprintf( string, sizeof( string ), "%i", ci->handicap );
			if ( cgs.gametype == GT_TOURNAMENT )
				CG_DrawSmallStringColor( iconx, y - SMALLCHAR_HEIGHT / 2, string, color );
			else
				CG_DrawSmallStringColor( iconx, y, string, color );
		}

		// draw the wins / losses
		if ( cgs.gametype == GT_TOURNAMENT ) {
			Com_sprintf( string, sizeof( string ), "%i/%i", ci->wins, ci->losses );
			if ( ci->handicap < 100 && !ci->botSkill ) {
				CG_DrawSmallStringColor( iconx, y + SMALLCHAR_HEIGHT / 2, string, color );
			} else {
				CG_DrawSmallStringColor( iconx, y, string, color );
			}
		}
	}

	// draw the face
	VectorClear( headAngles );
	headAngles[YAW] = 180;
	if ( largeFormat ) {
		CG_DrawHead( headx, y - ( ICON_SIZE - BIGCHAR_HEIGHT ) / 2, ICON_SIZE, ICON_SIZE,
		             score->client, headAngles );
	} else {
		CG_DrawHead( headx, y, 16, 16, score->client, headAngles );
	}

	// draw the score line
	if ( score->ping == -1 ) {
		Com_sprintf( string, sizeof( string ),
		             " connecting    %s", ci->name );
	} else if ( ci->team == TEAM_SPECTATOR ) {
		Com_sprintf( string, sizeof( string ),
		             " SPECT %3i %4i %s", score->ping, score->time, ci->name );
	} else {
		Com_sprintf( string, sizeof( string ),
		             "%5i %4i %4i %s", score->score, score->ping, score->time, ci->name );
	}

	// highlight your position
	if ( score->client == cg.snap->ps.clientNum ) {
		float hcolor[4];
		int rank;

		localClient = qtrue;

		if ( ( cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR ) ||
		     BG_IsTeamGametype( cgs.gametype ) ) {
			// Sago: I think this means that it doesn't matter if two players are tied in team game - only team score counts
			rank = -1;
		} else {
			rank = cg.snap->ps.persistant[PERS_RANK] & ~RANK_TIED_FLAG;
		}
		if ( rank == 0 ) {
			hcolor[0] = 0;
			hcolor[1] = 0;
			hcolor[2] = 0.7f;
		} else if ( rank == 1 ) {
			hcolor[0] = 0.7f;
			hcolor[1] = 0;
			hcolor[2] = 0;
		} else if ( rank == 2 ) {
			hcolor[0] = 0.7f;
			hcolor[1] = 0.7f;
			hcolor[2] = 0;
		} else {
			hcolor[0] = 0.7f;
			hcolor[1] = 0.7f;
			hcolor[2] = 0.7f;
		}

		hcolor[3] = fade * 0.7f;
		CG_FillRect( SB_OLD_SCORELINE_X + BIGCHAR_WIDTH + ( SB_RATING_WIDTH / 2 ), y,
		             640 - SB_OLD_SCORELINE_X - BIGCHAR_WIDTH, BIGCHAR_HEIGHT + 1, hcolor );
	}

	CG_DrawBigString( SB_OLD_SCORELINE_X + ( SB_RATING_WIDTH / 2 ), y, string, fade );

	// add the "ready" marker for intermission exiting
	if ( cg.snap->ps.stats[STAT_CLIENTS_READY] & ( 1 << score->client ) ) {
		CG_DrawBigStringColor( iconx, y, "READY", color );
	} else if ( cgs.gametype == GT_LMS ) {
		CG_DrawBigStringColor( iconx - 50, y, va( "*%i*", ci->isDead ), color );
	} else if ( ci->isDead ) {
		CG_DrawBigStringColor( iconx - 60, y, "DEAD", color );
	}
}

/*
=================
CG_DrawClientScoreHeader
=================
*/
static void CG_DrawClientScoreHeader( int y ) {
	const char *s;
	const char *info;
	const char *sysInfo;
	vec3_t angles;
	vec3_t origin;
	int x;

	info = CG_ConfigString( CS_SERVERINFO );
	sysInfo = CG_ConfigString( CS_SYSTEMINFO );

	x = SB_SCORELINE_X + BIGCHAR_WIDTH + ( SB_RATING_WIDTH / 2 );

	// draw the map name
	s = Info_ValueForKey( info, "mapname" );
	CG_DrawStringExt( x, y, Info_ValueForKey( info, "mapname" ), colorWhite, qfalse, qfalse, TINYCHAR_WIDTH / 1.5, TINYCHAR_HEIGHT - 1, 0 );

	x += CG_DrawStrlen( s ) * TINYCHAR_WIDTH / 1.6;

	// draw the slashes
	CG_DrawStringExt( x + 2, y, "/", colorCyan, qfalse, qfalse, TINYCHAR_WIDTH / 1.5, TINYCHAR_HEIGHT - 1, 0 );
	CG_DrawStringExt( x + 4, y, "/", colorTtCyan, qfalse, qfalse, TINYCHAR_WIDTH / 1.5, TINYCHAR_HEIGHT - 1, 0 );

	x += 11;

	// draw gametype
	if ( cgs.gametype == GT_FFA ) {
		s = "Free For All";
	} else if ( cgs.gametype == GT_TOURNAMENT ) {
		s = "Tournament";
	} else if ( cgs.gametype == GT_TEAM ) {
		s = "Team Deathmatch";
	} else if ( cgs.gametype == GT_CTF ) {
		s = "Capture the Flag";
	} else if ( cgs.gametype == GT_ELIMINATION ) {
		s = "Elimination";
	} else if ( cgs.gametype == GT_CTF_ELIMINATION ) {
		s = "CTF Elimination";
	} else if ( cgs.gametype == GT_LMS ) {
		s = "Last Man Standing";
	} else if ( cgs.gametype == GT_DOUBLE_D ) {
		s = "Double Domination";
	} else if ( cgs.gametype == GT_1FCTF ) {
		s = "One Flag CTF";
	} else if ( cgs.gametype == GT_OBELISK ) {
		s = "Overload";
	} else if ( cgs.gametype == GT_HARVESTER ) {
		s = "Harvester";
	} else if ( cgs.gametype == GT_DOMINATION ) {
		s = "Domination";
	} else {
		s = "";
	}
	CG_DrawStringExt( x, y, s, colorWhite, qfalse, qfalse, TINYCHAR_WIDTH / 1.5, TINYCHAR_HEIGHT - 1, 0 );

	x += CG_DrawStrlen( s ) * TINYCHAR_WIDTH / 1.6;

	// draw the slashes
	CG_DrawStringExt( x + 2, y, "/", colorGreen, qfalse, qfalse, TINYCHAR_WIDTH / 1.5, TINYCHAR_HEIGHT - 1, 0 );
	CG_DrawStringExt( x + 4, y, "/", colorTtGreen, qfalse, qfalse, TINYCHAR_WIDTH / 1.5, TINYCHAR_HEIGHT - 1, 0 );

	x += 11;

	// draw the server name
	s = Info_ValueForKey( info, "sv_hostname" );
	Q_strupr( (char *)s );
	CG_DrawStringExt( x, y, s, colorWhite, qfalse, qfalse, TINYCHAR_WIDTH / 1.5, TINYCHAR_HEIGHT - 1, 0 );

	x += CG_DrawStrlen( s ) * TINYCHAR_WIDTH / 1.6;

	s = Info_ValueForKey( sysInfo, "sv_cheats" );
	if ( s[0] == '1' ) {
		// draw the slashes
		CG_DrawStringExt( x + 2, y, "/", colorRed, qfalse, qfalse, TINYCHAR_WIDTH / 1.5, TINYCHAR_HEIGHT - 1, 0 );
		CG_DrawStringExt( x + 4, y, "/", colorTtRed, qfalse, qfalse, TINYCHAR_WIDTH / 1.5, TINYCHAR_HEIGHT - 1, 0 );

		x += 11;

		// draw cheats
		CG_DrawStringExt( x, y, "cheats enabled", colorWhite, qfalse, qfalse, TINYCHAR_WIDTH / 1.5, TINYCHAR_HEIGHT - 1, 0 );
	}

	// draw omega logo
	VectorClear( angles );
	origin[0] = 90;
	origin[1] = 0;
	origin[2] = -10;
	angles[YAW] = cg.time * 360 / 2048.0f;
	CG_Draw3DModel( 592, 432, ICON_SIZE, ICON_SIZE, cgs.media.omegaLogoModel, 0, origin, angles );
}

/*
=================
CG_DrawClientScore
=================
*/
static void CG_DrawClientScore( int y, score_t *score, float *color, float fade, qboolean largeFormat ) {
	char string[1024];
	vec3_t headAngles;
	centity_t *cent;
	clientInfo_t *ci;
	int iconx, headx;

	if ( score->client < 0 || score->client >= cgs.maxclients ) {
		Com_Printf( "Bad score->client: %i\n", score->client );
		return;
	}

	cent = &cg_entities[score->client];
	ci = &cgs.clientinfo[score->client];

	iconx = SB_BOTICON_X + ( SB_RATING_WIDTH / 2 );
	headx = SB_HEAD_X + ( SB_RATING_WIDTH / 2 );

	// draw the handicap or bot skill marker (unless player has flag)
	if ( ci->powerups & ( 1 << PW_NEUTRALFLAG ) ) {
		CG_DrawFlagModel( iconx - 3, y, 26, 26, TEAM_FREE, qfalse );
	} else if ( ci->powerups & ( 1 << PW_REDFLAG ) ) {
		CG_DrawFlagModel( iconx - 3, y, 26, 26, TEAM_RED, qfalse );
	} else if ( ci->powerups & ( 1 << PW_BLUEFLAG ) ) {
		CG_DrawFlagModel( iconx - 3, y, 26, 26, TEAM_BLUE, qfalse );
	} else {
		if ( ci->team != TEAM_SPECTATOR && cent->currentState.eFlags & EF_TALK ) {
			CG_DrawPic( iconx, y + 3, 21, 21, cgs.media.balloonShader );
		} else if ( cent->currentState.eFlags & EF_SPEAK ) {
			CG_DrawPic( iconx, y + 3, 21, 21, cgs.media.speakerShader );
		} else if ( cg_drawEmotes.integer && cent->currentState.generic1 & ( GEN_SMILEY_HAPPY | GEN_SMILEY_SAD | GEN_SMILEY_ANGRY | GEN_SMILEY_MOON ) ) {
			if ( cent->currentState.generic1 & GEN_SMILEY_HAPPY ) {
				CG_DrawPic( iconx, y + 3, 21, 21, cgs.media.smileyHappy );
			} else if ( cent->currentState.generic1 & GEN_SMILEY_SAD ) {
				CG_DrawPic( iconx, y + 3, 21, 21, cgs.media.smileySad );
			} else if ( cent->currentState.generic1 & GEN_SMILEY_ANGRY ) {
				CG_DrawPic( iconx, y + 3, 21, 21, cgs.media.smileyAngry );
			} else if ( cent->currentState.generic1 & GEN_SMILEY_MOON ) {
				CG_DrawPic( iconx, y + 3, 21, 21, cgs.media.smileyMoon );
			}
		} else if ( ci->botSkill > 0 && ci->botSkill <= 5 ) {
			if ( cg_drawIcons.integer ) {
				CG_DrawPic( iconx, y + 3, 21, 21, cgs.media.botSkillShaders[ci->botSkill - 1] );
			}
		} else if ( cg.warmup < 0 && ci->team != TEAM_SPECTATOR && cgs.startWhenReady ) {
			if ( cg.readyMask & ( 1 << score->client ) ) {
				CG_DrawSmallStringColor( iconx - BIGCHAR_WIDTH - 5, y + 6, "READY", colorGreen );
			}
		} else if ( ci->handicap < 100 ) {
			Com_sprintf( string, sizeof( string ), "%i", ci->handicap );
			CG_DrawSmallStringColor( iconx + 3, y + 6, string, color );
		}

		// draw the wins / losses
		if ( cgs.gametype == GT_TOURNAMENT && !cg.warmup ) {
			Com_sprintf( string, sizeof( string ), "%i/%i", ci->wins, ci->losses );
			if ( ci->handicap < 100 || ci->botSkill ) {
				CG_DrawSmallStringColor( iconx - 28, y + 6, string, color );
			} else {
				CG_DrawSmallStringColor( iconx - 2, y + 6, string, color );
			}
		}
	}

	// draw the face
	if ( ( cent->currentState.eFlags & EF_DEAD && !BG_IsElimGametype( cgs.gametype ) ) || ( ci->isDead && cgs.gametype != GT_LMS ) ) {
		CG_DrawPic( headx + 2, y + 2, BIGCHAR_HEIGHT + 7, BIGCHAR_HEIGHT + 7, cgs.media.skullShader );
	} else {
		VectorClear( headAngles );
		if ( score->client == cg.snap->ps.clientNum ) {
			headAngles[YAW] = 180 + 60 * sin( cg.time / 2000.0 );
		} else {
			headAngles[YAW] = 180;
		}
		CG_DrawHead( headx, y, BIGCHAR_HEIGHT + 11, BIGCHAR_HEIGHT + 11, score->client, headAngles );
	}

	if ( cg.snap->ps.stats[STAT_TEAM_LOCKED] & LOCKED ) {
		CG_DrawTinyString( 260, 92, "Teams are locked", 0.5f );
	}

	// highlight your position
	if ( score->client == cg.snap->ps.clientNum ) {
		float hcolor[4];
		int rank;

		localClient = qtrue;

		if ( ( cg.snap->ps.persistant[PERS_TEAM] == TEAM_SPECTATOR ) ||
		     BG_IsTeamGametype( cgs.gametype ) ) {
			// Sago: I think this means that it doesn't matter if two players are tied in team game - only team score counts
			rank = -1;
		} else {
			rank = cg.snap->ps.persistant[PERS_RANK] & ~RANK_TIED_FLAG;
		}
		if ( rank == 0 ) {
			hcolor[0] = 0;
			hcolor[1] = 0;
			hcolor[2] = 0.7f;
		} else if ( rank == 1 ) {
			hcolor[0] = 0.7f;
			hcolor[1] = 0;
			hcolor[2] = 0;
		} else if ( rank == 2 ) {
			hcolor[0] = 0.7f;
			hcolor[1] = 0.7f;
			hcolor[2] = 0;
		} else {
			hcolor[0] = 0.7f;
			hcolor[1] = 0.7f;
			hcolor[2] = 0.7f;
		}

		hcolor[3] = fade * 0.5f;
		CG_FillRect( SB_SCORELINE_X + BIGCHAR_WIDTH + ( SB_RATING_WIDTH / 2 ), y,
		             640 - SB_SCORELINE_X - BIGCHAR_WIDTH * 6, BIGCHAR_HEIGHT + 11, hcolor );
	}

	// draw score
	if ( score->ping == -1 ) {
		Com_sprintf( string, sizeof( string ),
		             "connecting" );
	} else if ( ci->team == TEAM_SPECTATOR ) {
		Com_sprintf( string, sizeof( string ),
		             "SPEC" );
	} else {
		Com_sprintf( string, sizeof( string ),
		             "%4i", score->score );
	}
	CG_DrawSmallString( SB_SCORE_X - 44, y + 6, string, fade );

	// draw captures
	if ( BG_IsCTFGametype( cgs.gametype ) && !( score->ping == -1 || ci->team == TEAM_SPECTATOR ) ) {
		Com_sprintf( string, sizeof( string ),
		             "%2i", score->captures );
		CG_DrawSmallString( SB_SCORE_X + 4 * SMALLCHAR_WIDTH, y + 6, string, fade );
	}

	// draw time
	if ( score->ping != -1 ) {
		int timeX;

		if ( BG_IsCTFGametype( cgs.gametype ) ) {
			timeX = SB_TIME_X + 1;
		} else {
			timeX = SB_TIME_X - 54;
		}

		Com_sprintf( string, sizeof( string ),
		             "%3i:%02i", score->time / 60, score->time - ( score->time / 60 ) * 60 );
		CG_DrawStringExt( timeX, y + 6, string, colorLtGrey, qtrue, qfalse, SMALLCHAR_WIDTH / 1.25, SMALLCHAR_HEIGHT, 0 );
	}

	// draw name
	{
		int nameX;

		if ( BG_IsCTFGametype( cgs.gametype ) ) {
			nameX = SB_NAME_X - 3 * SMALLCHAR_WIDTH - 1;
		} else {
			nameX = SB_NAME_X - 49;
		}

		Com_sprintf( string, sizeof( string ),
		             "%s", ci->name );
		CG_DrawMediumString( nameX, y + 6, string, fade );
	}

	// draw accuracy
	if ( score->ping != -1 ) {
		Com_sprintf( string, sizeof( string ),
		             "%3i%%", score->accuracy );
		CG_DrawStringExt( SB_ACCURACY_X - 48, y + 6, string, colorLtGrey, qtrue, qfalse, SMALLCHAR_WIDTH / 1.25, SMALLCHAR_HEIGHT, 0 );
	}

	// draw ratio
	if ( !( score->ping == -1 || ci->team == TEAM_SPECTATOR ) ) {
		float hcolor[4];
		Com_sprintf( string, sizeof( string ),
		             "%3i/%-3i", score->kills, score->deaths );

		if ( score->kills > score->deaths ) {
			Vector4Copy( colorGreen, hcolor );
		} else if ( score->deaths > score->kills ) {
			Vector4Copy( colorRed, hcolor );
		} else {
			Vector4Copy( colorWhite, hcolor );
		}
		hcolor[3] = fade;

		CG_DrawSmallStringColor( SB_RATIO_X - 64, y + 6, string, hcolor );
	}

	// draw ping
	if ( !( score->ping == -1 || ci->botSkill ) ) {
		Com_sprintf( string, sizeof( string ),
		             "%3i", score->ping );
		if ( score->ping >= 300 ) {
			CG_DrawSmallStringColor( SB_PING_X - 44, y + 6, string, colorRed );
		} else if ( score->ping >= 200 ) {
			CG_DrawSmallStringColor( SB_PING_X - 44, y + 6, string, colorOrange );
		} else if ( score->ping >= 100 ) {
			CG_DrawSmallStringColor( SB_PING_X - 44, y + 6, string, colorYellow );
		} else {
			CG_DrawSmallStringColor( SB_PING_X - 44, y + 6, string, colorGreen );
		}
	}

	// add the "ready" marker for intermission exiting
	if ( cg.snap->ps.stats[STAT_CLIENTS_READY] & ( 1 << score->client ) ) {
		CG_DrawSmallStringColor( iconx - BIGCHAR_WIDTH - 5, y + 6, "READY", colorGreen );
	} else if ( cgs.gametype == GT_LMS ) {
		CG_DrawSmallStringColor( iconx - 30, y + 6, va( "*%i*", ci->isDead ), color );
	}
}

/*
=================
CG_TeamScoreboard
=================
*/
static int CG_TeamScoreboard( int y, team_t team, float fade, int maxClients, int lineHeight, qboolean noDraw ) {
	int i;
	score_t *score;
	float color[4];
	int count;
	clientInfo_t *ci;

	color[0] = color[1] = color[2] = 1.0f;
	color[3] = fade;

	count = 0;
	for ( i = 0; i < cg.numScores && count < maxClients; i++ ) {
		score = &cg.scores[i];
		ci = &cgs.clientinfo[score->client];

		if ( team != ci->team ) {
			continue;
		}

		if ( !noDraw ) {
			if ( cg_drawOldScoreboard.integer ) {
				CG_DrawOldClientScore( y + lineHeight * count, score, color, fade, lineHeight == SB_NORMAL_HEIGHT );
			} else {
				CG_DrawClientScore( y + lineHeight * count, score, color, fade, lineHeight == SB_NORMAL_HEIGHT );
			}
		}

		count++;
	}

	return count;
}

/*
=================
CG_DrawOldScoreboard

Draw the old in-game scoreboard
=================
 */
qboolean CG_DrawOldScoreboard( void ) {
	int x, y, w, i, n1, n2;
	float fade;
	float *fadeColor;
	char *s;
	int maxClients;
	int lineHeight;
	int topBorderSize, bottomBorderSize;

	// don't draw anything if the menu or console is up
	if ( cg_paused.integer ) {
		cg.deferredPlayerLoading = 0;
		return qfalse;
	}

	if ( cgs.gametype == GT_SINGLE_PLAYER && cg.predictedPlayerState.pm_type == PM_INTERMISSION ) {
		cg.deferredPlayerLoading = 0;
		return qfalse;
	}

	// don't draw scoreboard during death while warmup up
	if ( cg.warmup && !cg.showScores ) {
		return qfalse;
	}

	if ( cg.showScores || ( cg.predictedPlayerState.pm_type == PM_DEAD && !cgs.spectateOnDeath ) ||
	     cg.predictedPlayerState.pm_type == PM_INTERMISSION ) {
		fade = 1.0f;
		fadeColor = colorWhite;
	} else {
		fadeColor = CG_FadeColor( cg.scoreFadeTime, FADE_TIME );

		if ( !fadeColor ) {
			// next time scoreboard comes up, don't print killer
			cg.deferredPlayerLoading = 0;
			cg.killerName[0] = 0;
			return qfalse;
		}
		fade = *fadeColor;
	}

	// fragged by ... line
	if ( cg.killerName[0] ) {
		s = va( "Fragged by %s", cg.killerName );
		w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH;
		x = ( SCREEN_WIDTH - w ) / 2;
		y = 40;
		CG_DrawBigString( x, y, s, fade );
	}

	// current rank
	if ( !BG_IsTeamGametype( cgs.gametype ) ) {
		if ( cg.snap->ps.persistant[PERS_TEAM] != TEAM_SPECTATOR ) {
			s = va( "%s place with %i",
			        CG_PlaceString( cg.snap->ps.persistant[PERS_RANK] + 1 ),
			        cg.snap->ps.persistant[PERS_SCORE] );
			w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH;
			x = ( SCREEN_WIDTH - w ) / 2;
			y = 60;
			CG_DrawBigString( x, y, s, fade );
		}
	} else {
		if ( cg.teamScores[0] == cg.teamScores[1] ) {
			s = va( "Teams are tied at %i", cg.teamScores[0] );
		} else if ( cg.teamScores[0] >= cg.teamScores[1] ) {
			s = va( "Red leads %i to %i", cg.teamScores[0], cg.teamScores[1] );
		} else {
			s = va( "Blue leads %i to %i", cg.teamScores[1], cg.teamScores[0] );
		}

		w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH;
		x = ( SCREEN_WIDTH - w ) / 2;
		y = 60;
		CG_DrawBigString( x, y, s, fade );
	}

	// scoreboard
	y = SB_HEADER;

	CG_DrawPic( SB_OLD_SCORE_X + ( SB_RATING_WIDTH / 2 ), y, 64, 32, cgs.media.scoreboardScore );
	CG_DrawPic( SB_OLD_PING_X - ( SB_RATING_WIDTH / 2 ), y, 64, 32, cgs.media.scoreboardPing );
	CG_DrawPic( SB_OLD_TIME_X - ( SB_RATING_WIDTH / 2 ), y, 64, 32, cgs.media.scoreboardTime );
	CG_DrawPic( SB_OLD_NAME_X - ( SB_RATING_WIDTH / 2 ), y, 64, 32, cgs.media.scoreboardName );

	y = SB_TOP;

	// If there are more than SB_MAXCLIENTS_NORMAL, use the interleaved scores
	if ( cg.numScores > SB_MAXCLIENTS_NORMAL ) {
		maxClients = SB_OLD_MAXCLIENTS_INTER;
		lineHeight = SB_OLD_INTER_HEIGHT;
		topBorderSize = 8;
		bottomBorderSize = 16;
	} else {
		maxClients = SB_MAXCLIENTS_NORMAL;
		lineHeight = SB_NORMAL_HEIGHT;
		topBorderSize = 16;
		bottomBorderSize = 16;
	}

	localClient = qfalse;

	if ( BG_IsTeamGametype( cgs.gametype ) ) {
		//
		// teamplay scoreboard
		//
		y += lineHeight / 2;

		if ( cg.teamScores[0] >= cg.teamScores[1] ) {
			n1 = CG_TeamScoreboard( y, TEAM_RED, fade, maxClients, lineHeight, qfalse );
			CG_DrawTeamBackground( 0, y - topBorderSize, 640, n1 * lineHeight + bottomBorderSize, 0.33f, TEAM_RED );
			y += ( n1 * lineHeight ) + BIGCHAR_HEIGHT;
			maxClients -= n1;
			n2 = CG_TeamScoreboard( y, TEAM_BLUE, fade, maxClients, lineHeight, qfalse );
			CG_DrawTeamBackground( 0, y - topBorderSize, 640, n2 * lineHeight + bottomBorderSize, 0.33f, TEAM_BLUE );
			y += ( n2 * lineHeight ) + BIGCHAR_HEIGHT;
			maxClients -= n2;
		} else {
			n1 = CG_TeamScoreboard( y, TEAM_BLUE, fade, maxClients, lineHeight, qfalse );
			CG_DrawTeamBackground( 0, y - topBorderSize, 640, n1 * lineHeight + bottomBorderSize, 0.33f, TEAM_BLUE );
			y += ( n1 * lineHeight ) + BIGCHAR_HEIGHT;
			maxClients -= n1;
			n2 = CG_TeamScoreboard( y, TEAM_RED, fade, maxClients, lineHeight, qfalse );
			CG_DrawTeamBackground( 0, y - topBorderSize, 640, n2 * lineHeight + bottomBorderSize, 0.33f, TEAM_RED );
			y += ( n2 * lineHeight ) + BIGCHAR_HEIGHT;
			maxClients -= n2;
		}
		n1 = CG_TeamScoreboard( y, TEAM_SPECTATOR, fade, maxClients, lineHeight, qfalse );
		y += ( n1 * lineHeight ) + BIGCHAR_HEIGHT;

	} else {
		//
		// free for all scoreboard
		//
		n1 = CG_TeamScoreboard( y, TEAM_FREE, fade, maxClients, lineHeight, qfalse );
		y += ( n1 * lineHeight ) + BIGCHAR_HEIGHT;
		n2 = CG_TeamScoreboard( y, TEAM_SPECTATOR, fade, maxClients - n1, lineHeight, qfalse );
		y += ( n2 * lineHeight ) + BIGCHAR_HEIGHT;
	}

	if ( !localClient ) {
		// draw local client at the bottom
		for ( i = 0; i < cg.numScores; i++ ) {
			if ( cg.scores[i].client == cg.snap->ps.clientNum ) {
				CG_DrawOldClientScore( y, &cg.scores[i], fadeColor, fade, lineHeight == SB_NORMAL_HEIGHT );
				break;
			}
		}
	}

	// load any models that have been deferred
	if ( ++cg.deferredPlayerLoading > 10 ) {
		CG_LoadDeferredPlayers();
	}

	return qtrue;
}

/*
=================
CG_DrawNewScoreboard

Draw the new in-game scoreboard
=================
*/
qboolean CG_DrawNewScoreboard( void ) {
	int x, y, w, i, n1, n2;
	float fade = 0.0f;
	float *fadeColor;
	float color[4];
	char *s;
	int maxClients;
	int lineHeight;
	int topBorderSize, bottomBorderSize, leftBorderSize, rightBorderSize;

	color[0] = color[1] = color[2] = 1.0f;
	color[3] = fade;

	// don't draw anything if the menu or console is up
	if ( cg_paused.integer ) {
		cg.deferredPlayerLoading = 0;
		return qfalse;
	}

	if ( cgs.gametype == GT_SINGLE_PLAYER && cg.predictedPlayerState.pm_type == PM_INTERMISSION ) {
		cg.deferredPlayerLoading = 0;
		return qfalse;
	}

	// don't draw scoreboard during death while warmup up
	if ( cg.warmup && !cg.showScores ) {
		return qfalse;
	}

	if ( cg.showScores || ( cg.predictedPlayerState.pm_type == PM_DEAD && !cgs.spectateOnDeath ) ||
	     cg.predictedPlayerState.pm_type == PM_INTERMISSION ) {
		fade = 1.0f;
		fadeColor = colorWhite;
	} else {
		fadeColor = CG_FadeColor( cg.scoreFadeTime, FADE_TIME );

		// next time scoreboard comes up, don't print killer
		cg.deferredPlayerLoading = 0;
		cg.killerName[0] = 0;
		return qfalse;
	}

	if ( cg.scoresRequestTime + 1000 < cg.time ) {
		// the scores are more than one second out of data,
		// so request new ones
		cg.scoresRequestTime = cg.time;
		trap_SendClientCommand( "score" );
	}

	// fragged by ... line
	if ( cg.killerName[0] ) {
		s = va( "Fragged by %s", cg.killerName );
		w = CG_DrawStrlen( s ) * MEDIUMCHAR_WIDTH;
		x = ( SCREEN_WIDTH - w ) / 2;
		y = 28;
		CG_DrawMediumString( x, y, s, fade );
	}

	// current rank
	if ( !BG_IsTeamGametype( cgs.gametype ) ) {
		if ( cg.snap->ps.persistant[PERS_TEAM] != TEAM_SPECTATOR ) {
			s = va( "%s place with %i",
			        CG_PlaceString( cg.snap->ps.persistant[PERS_RANK] + 1 ),
			        cg.snap->ps.persistant[PERS_SCORE] );
			w = CG_DrawStrlen( s ) * MEDIUMCHAR_WIDTH;
			x = ( SCREEN_WIDTH - w ) / 2;
			y = 60;
			CG_DrawMediumString( x, y + 5, s, fade );
		}
	} else {
		if ( cg.teamScores[0] == cg.teamScores[1] ) {
			CG_DrawStringExt( ( SCREEN_WIDTH - 5 * SMALLCHAR_WIDTH ) / 2, 54, "Teams", colorWhite, qtrue, qfalse, SMALLCHAR_WIDTH, SMALLCHAR_HEIGHT, 0 );
			CG_DrawStringExt( ( SCREEN_WIDTH - 4 * SMALLCHAR_WIDTH ) / 2, 54 + SMALLCHAR_HEIGHT, "tied", colorWhite, qtrue, qfalse, SMALLCHAR_WIDTH, SMALLCHAR_HEIGHT, 0 );
		} else if ( cg.teamScores[0] > cg.teamScores[1] ) {
			CG_DrawStringExt( ( SCREEN_WIDTH - 3 * SMALLCHAR_WIDTH ) / 2, 54, "Red", colorCornellRed, qtrue, qfalse, SMALLCHAR_WIDTH, SMALLCHAR_HEIGHT, 0 );
			CG_DrawStringExt( ( SCREEN_WIDTH - 5 * SMALLCHAR_WIDTH ) / 2, 54 + SMALLCHAR_HEIGHT, "leads", colorCornellRed, qtrue, qfalse, SMALLCHAR_WIDTH, SMALLCHAR_HEIGHT, 0 );
		} else {
			CG_DrawStringExt( ( SCREEN_WIDTH - 4 * SMALLCHAR_WIDTH ) / 2, 54, "Blue", colorRoyalBlue, qtrue, qfalse, SMALLCHAR_WIDTH, SMALLCHAR_HEIGHT, 0 );
			CG_DrawStringExt( ( SCREEN_WIDTH - 5 * SMALLCHAR_WIDTH ) / 2, 54 + SMALLCHAR_HEIGHT, "leads", colorRoyalBlue, qtrue, qfalse, SMALLCHAR_WIDTH, SMALLCHAR_HEIGHT, 0 );
		}

		s = va( "%i", cg.teamScores[0] );
		w = CG_DrawStrlen( s ) * GIANTCHAR_WIDTH * 2;
		x = ( SCREEN_WIDTH - w ) / 2 - 26;
		CG_DrawStringExt( x, 47, s, colorCornellRed, qtrue, qtrue, GIANTCHAR_WIDTH, GIANTCHAR_HEIGHT, 0 );

		s = va( "%i", cg.teamScores[1] );
		x = SCREEN_WIDTH / 2 + 27;
		CG_DrawStringExt( x, 47, s, colorRoyalBlue, qtrue, qtrue, GIANTCHAR_WIDTH, GIANTCHAR_HEIGHT, 0 );
	}

	// scoreboard
	y = SB_HEADER;

	color[0] = 0.0f;
	color[1] = 0.5f;
	color[2] = 1.0f;
	color[3] = 0.5f;
	CG_DrawSmallStringColor( SB_SCORE_X - ( SB_RATING_WIDTH / 2 ), y + 15, "Score", color );

	if ( BG_IsCTFGametype( cgs.gametype ) ) {
		CG_DrawSmallStringColor( SB_SCORE_X + SMALLCHAR_WIDTH, y + 15, "Captures", color );
		CG_DrawSmallStringColor( SB_TIME_X + SMALLCHAR_WIDTH, y + 15, "Time", color );
		CG_DrawSmallStringColor( SB_NAME_X - 3 * SMALLCHAR_WIDTH, y + 15, "Name", color );
	} else {
		CG_DrawSmallStringColor( SB_TIME_X - ( SB_RATING_WIDTH / 2 ), y + 15, "Time", color );
		CG_DrawSmallStringColor( SB_NAME_X - ( SB_RATING_WIDTH / 2 ), y + 15, "Name", color );
	}
	CG_DrawSmallStringColor( SB_ACCURACY_X - ( SB_RATING_WIDTH / 2 ), y + 15, "Acc", color );
	CG_DrawSmallStringColor( SB_RATIO_X - ( SB_RATING_WIDTH / 2 ), y + 15, "K/D", color );
	CG_DrawSmallStringColor( SB_PING_X - ( SB_RATING_WIDTH / 2 ), y + 15, "Ping", color );

	y = SB_TOP;

	maxClients = SB_MAXCLIENTS_INTER;
	lineHeight = SB_INTER_HEIGHT;
	topBorderSize = 8;
	bottomBorderSize = 16;
	leftBorderSize = 4;
	rightBorderSize = 8;

	localClient = qfalse;

	if ( BG_IsTeamGametype( cgs.gametype ) ) {
		//
		// teamplay scoreboard
		//
		y += lineHeight / 2;

		if ( cg.teamScores[0] >= cg.teamScores[1] ) {
			n1 = CG_TeamScoreboard( y, TEAM_RED, fade, maxClients, lineHeight, qtrue );
			CG_DrawTeamBackground( SB_SCORELINE_X + BIGCHAR_WIDTH + ( SB_RATING_WIDTH / 2 ) - leftBorderSize, y - topBorderSize, 640 - SB_SCORELINE_X - BIGCHAR_WIDTH * 6 + rightBorderSize, n1 * lineHeight + bottomBorderSize, 0.5f, TEAM_RED );
			CG_DrawRect( SB_SCORELINE_X + BIGCHAR_WIDTH + ( SB_RATING_WIDTH / 2 ) - leftBorderSize, y - topBorderSize, 640 - SB_SCORELINE_X - BIGCHAR_WIDTH * 6 + rightBorderSize, n1 * lineHeight + bottomBorderSize, 0.5f, colorBlack );
			CG_TeamScoreboard( y, TEAM_RED, fade, maxClients, lineHeight, qfalse );
			y += ( n1 * lineHeight ) + BIGCHAR_HEIGHT;
			maxClients -= n1;
			n2 = CG_TeamScoreboard( y, TEAM_BLUE, fade, maxClients, lineHeight, qtrue );
			CG_DrawTeamBackground( SB_SCORELINE_X + BIGCHAR_WIDTH + ( SB_RATING_WIDTH / 2 ) - leftBorderSize, y - topBorderSize, 640 - SB_SCORELINE_X - BIGCHAR_WIDTH * 6 + rightBorderSize, n2 * lineHeight + bottomBorderSize, 0.5f, TEAM_BLUE );
			CG_DrawRect( SB_SCORELINE_X + BIGCHAR_WIDTH + ( SB_RATING_WIDTH / 2 ) - leftBorderSize, y - topBorderSize - 0.5f, 640 - SB_SCORELINE_X - BIGCHAR_WIDTH * 6 + rightBorderSize, n2 * lineHeight + bottomBorderSize + 0.5f, 0.5f, colorBlack );
			CG_TeamScoreboard( y, TEAM_BLUE, fade, maxClients, lineHeight, qfalse );
			y += ( n2 * lineHeight ) + BIGCHAR_HEIGHT;
			maxClients -= n2;
		} else {
			n1 = CG_TeamScoreboard( y, TEAM_BLUE, fade, maxClients, lineHeight, qtrue );
			CG_DrawTeamBackground( SB_SCORELINE_X + BIGCHAR_WIDTH + ( SB_RATING_WIDTH / 2 ) - leftBorderSize, y - topBorderSize, 640 - SB_SCORELINE_X - BIGCHAR_WIDTH * 6 + rightBorderSize, n1 * lineHeight + bottomBorderSize, 0.5f, TEAM_BLUE );
			CG_DrawRect( SB_SCORELINE_X + BIGCHAR_WIDTH + ( SB_RATING_WIDTH / 2 ) - leftBorderSize, y - topBorderSize, 640 - SB_SCORELINE_X - BIGCHAR_WIDTH * 6 + rightBorderSize, n1 * lineHeight + bottomBorderSize, 0.5f, colorBlack );
			CG_TeamScoreboard( y, TEAM_BLUE, fade, maxClients, lineHeight, qfalse );
			y += ( n1 * lineHeight ) + BIGCHAR_HEIGHT;
			maxClients -= n1;
			n2 = CG_TeamScoreboard( y, TEAM_RED, fade, maxClients, lineHeight, qtrue );
			CG_DrawTeamBackground( SB_SCORELINE_X + BIGCHAR_WIDTH + ( SB_RATING_WIDTH / 2 ) - leftBorderSize, y - topBorderSize, 640 - SB_SCORELINE_X - BIGCHAR_WIDTH * 6 + rightBorderSize, n2 * lineHeight + bottomBorderSize, 0.5f, TEAM_RED );
			CG_DrawRect( SB_SCORELINE_X + BIGCHAR_WIDTH + ( SB_RATING_WIDTH / 2 ) - leftBorderSize, y - topBorderSize - 0.5f, 640 - SB_SCORELINE_X - BIGCHAR_WIDTH * 6 + rightBorderSize, n2 * lineHeight + bottomBorderSize + 0.5f, 0.5f, colorBlack );
			CG_TeamScoreboard( y, TEAM_RED, fade, maxClients, lineHeight, qfalse );
			y += ( n2 * lineHeight ) + BIGCHAR_HEIGHT;
			maxClients -= n2;
		}
		n1 = CG_TeamScoreboard( y, TEAM_SPECTATOR, fade, maxClients, lineHeight, qfalse );
		if ( n1 > 0 ) {
			y += ( n1 * lineHeight ) + BIGCHAR_HEIGHT;
		}

	} else {
		//
		// free for all scoreboard
		//
		y += lineHeight / 2;
		n1 = CG_TeamScoreboard( y, TEAM_FREE, fade, maxClients, lineHeight, qtrue );
		CG_DrawTeamBackground( SB_SCORELINE_X + BIGCHAR_WIDTH + ( SB_RATING_WIDTH / 2 ) - leftBorderSize, y - topBorderSize, 640 - SB_SCORELINE_X - BIGCHAR_WIDTH * 6 + rightBorderSize, n1 * lineHeight + bottomBorderSize, 0.5f, 0 );
		CG_DrawRect( SB_SCORELINE_X + BIGCHAR_WIDTH + ( SB_RATING_WIDTH / 2 ) - leftBorderSize, y - topBorderSize, 640 - SB_SCORELINE_X - BIGCHAR_WIDTH * 6 + rightBorderSize, n1 * lineHeight + bottomBorderSize, 0.5f, colorBlack );
		CG_TeamScoreboard( y, TEAM_FREE, fade, maxClients, lineHeight, qfalse );
		y += ( n1 * lineHeight ) + BIGCHAR_HEIGHT;
		n2 = CG_TeamScoreboard( y, TEAM_SPECTATOR, fade, maxClients - n1, lineHeight, qfalse );
		if ( n2 > 0 ) {
			y += ( n2 * lineHeight ) + BIGCHAR_HEIGHT;
		}
	}

	if ( !localClient ) {
		// draw local client at the bottom
		for ( i = 0; i < cg.numScores; i++ ) {
			if ( cg.scores[i].client == cg.snap->ps.clientNum ) {
				CG_DrawClientScore( y, &cg.scores[i], fadeColor, fade, lineHeight == SB_NORMAL_HEIGHT );
				break;
			}
		}
	}

	CG_DrawClientScoreHeader( y );

	// load any models that have been deferred
	if ( ++cg.deferredPlayerLoading > 10 ) {
		CG_LoadDeferredPlayers();
	}

	return qtrue;
}

//================================================================================

/*
================
CG_CenterGiantLine
================
*/
static void CG_CenterGiantLine( float y, const char *string ) {
	float x;
	vec4_t color;

	color[0] = 1;
	color[1] = 1;
	color[2] = 1;
	color[3] = 1;

	x = 0.5f * ( 640 - GIANT_WIDTH * CG_DrawStrlen( string ) );

	CG_DrawStringExt( x, y, string, color, qtrue, qtrue, GIANT_WIDTH, GIANT_HEIGHT, 0 );
}

/*
=================
CG_DrawTourneyScoreboard

Draw the oversize scoreboard for tournements
=================
*/
void CG_DrawOldTourneyScoreboard( void ) {
	const char *s;
	vec4_t color;
	int min, tens, ones;
	clientInfo_t *ci;
	int y;
	int i;

	// request more scores regularly
	if ( cg.scoresRequestTime + 2000 < cg.time ) {
		cg.scoresRequestTime = cg.time;
		trap_SendClientCommand( "score" );
	}

	// draw the dialog background
	color[0] = color[1] = color[2] = 0;
	color[3] = 1;
	CG_FillRect( 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, color );

	color[0] = 1;
	color[1] = 1;
	color[2] = 1;
	color[3] = 1;

	// print the message of the day
	s = CG_ConfigString( CS_MOTD );
	if ( !s[0] ) {
		s = "Scoreboard";
	}

	// print optional title
	CG_CenterGiantLine( 8, s );

	// print server time
	ones = cg.time / 1000;
	min = ones / 60;
	ones %= 60;
	tens = ones / 10;
	ones %= 10;
	s = va( "%i:%i%i", min, tens, ones );

	CG_CenterGiantLine( 64, s );

	// print the two scores

	y = 160;
	if ( BG_IsTeamGametype( cgs.gametype ) ) {
		//
		// teamplay scoreboard
		//
		CG_DrawStringExt( 8, y, "Red Team", color, qtrue, qtrue, GIANT_WIDTH, GIANT_HEIGHT, 0 );
		s = va( "%i", cg.teamScores[0] );
		CG_DrawStringExt( 632 - GIANT_WIDTH * strlen( s ), y, s, color, qtrue, qtrue, GIANT_WIDTH, GIANT_HEIGHT, 0 );

		y += 64;

		CG_DrawStringExt( 8, y, "Blue Team", color, qtrue, qtrue, GIANT_WIDTH, GIANT_HEIGHT, 0 );
		s = va( "%i", cg.teamScores[1] );
		CG_DrawStringExt( 632 - GIANT_WIDTH * strlen( s ), y, s, color, qtrue, qtrue, GIANT_WIDTH, GIANT_HEIGHT, 0 );
	} else {
		//
		// free for all scoreboard
		//
		for ( i = 0; i < MAX_CLIENTS; i++ ) {
			ci = &cgs.clientinfo[i];
			if ( !ci->infoValid ) {
				continue;
			}
			if ( ci->team != TEAM_FREE ) {
				continue;
			}

			CG_DrawStringExt( 8, y, ci->name, color, qtrue, qtrue, GIANT_WIDTH, GIANT_HEIGHT, 0 );
			s = va( "%i", ci->score );
			CG_DrawStringExt( 632 - GIANT_WIDTH * strlen( s ), y, s, color, qtrue, qtrue, GIANT_WIDTH, GIANT_HEIGHT, 0 );
			y += 64;
		}
	}
}
