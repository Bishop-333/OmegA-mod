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

#include "g_local.h"

/*
===============
G_DamageFeedback

Called just before a snapshot is sent to the given player.
Totals up all damage and generates both the player_state_t
damage values to that client for pain blends and kicks, and
global pain sound events for all clients.
===============
*/
static void P_DamageFeedback( gentity_t *player ) {
	gclient_t *client;
	float count;
	vec3_t angles;

	client = player->client;
	if ( client->ps.pm_type == PM_DEAD || client->ps.pm_type == PM_SPECTATOR ) {
		return;
	}

	if ( level.time < client->respawnTime + g_spawnprotect.integer && client->spawnprotected ) {
		client->ps.powerups[PW_BATTLESUIT] = -1;
	}

	// total points of damage shot at the player this frame
	count = client->damage_blood + client->damage_armor;
	if ( count == 0 ) {
		return; // didn't take any damage
	}

	if ( count > 255 ) {
		count = 255;
	}

	// send the information to the client

	// world damage (falling, slime, etc) uses a special code
	// to make the blend blob centered instead of positional
	if ( client->damage_fromWorld ) {
		client->ps.damagePitch = 255;
		client->ps.damageYaw = 255;

		client->damage_fromWorld = qfalse;
	} else {
		vectoangles( client->damage_from, angles );
		client->ps.damagePitch = angles[PITCH] / 360.0f * 256;
		client->ps.damageYaw = angles[YAW] / 360.0f * 256;
	}

	// play an appropriate pain sound
	if ( ( level.time > player->pain_debounce_time ) && !( player->flags & FL_GODMODE ) ) {
		player->pain_debounce_time = level.time + 700;
		G_AddEvent( player, EV_PAIN, player->health );
		client->ps.damageEvent++;
	}

	client->ps.damageCount = count;

	//
	// clear totals
	//
	client->damage_blood = 0;
	client->damage_armor = 0;
	client->damage_knockback = 0;
}

/*
=============
P_WorldEffects

Check for lava / slime contents and drowning
=============
*/
static void P_WorldEffects( gentity_t *ent ) {
	qboolean envirosuit;
	int waterlevel;

	if ( ent->client->noclip ) {
		ent->client->airOutTime = level.time + 12000; // don't need air
		return;
	}

	waterlevel = ent->waterlevel;

	envirosuit = ent->client->ps.powerups[PW_BATTLESUIT] > level.time;

	//
	// check for drowning
	//
	if ( waterlevel == 3 ) {
		// envirosuit give air
		if ( envirosuit ) {
			ent->client->airOutTime = level.time + 10000;
		}

		// if out of air and if g_waterDamage is enabled, start drowning
		if ( ent->client->airOutTime < level.time && g_waterDamage.integer ) {
			// drown!
			ent->client->airOutTime += 1000;
			if ( ent->health > 0 ) {
				// take more damage the longer underwater
				ent->damage += 2;
				if ( ent->damage > 15 )
					ent->damage = 15;

				// don't play a normal pain sound
				ent->pain_debounce_time = level.time + 200;

				G_Damage( ent, NULL, NULL, NULL, NULL,
				          ent->damage, DAMAGE_NO_ARMOR, MOD_WATER );
			}
		}
	} else {
		ent->client->airOutTime = level.time + 12000;
		ent->damage = 2;
	}

	//
	// check for sizzle damage (move to pmove?)
	//
	if ( waterlevel &&
	     ( ent->watertype & ( CONTENTS_LAVA | CONTENTS_SLIME ) ) ) {
		if ( ( ent->health > 0 || ent->client->frozen == FROZEN_ONMAP ) && ent->pain_debounce_time <= level.time ) {

			if ( envirosuit ) {
				G_AddEvent( ent, EV_POWERUP_BATTLESUIT, 0 );
			} else {
				if ( ent->watertype & CONTENTS_LAVA ) {
					G_Damage( ent, NULL, NULL, NULL, NULL,
					          30 * waterlevel, 0, MOD_LAVA );
				}

				if ( ent->watertype & CONTENTS_SLIME ) {
					G_Damage( ent, NULL, NULL, NULL, NULL,
					          10 * waterlevel, 0, MOD_SLIME );
				}
			}
		}
	}
}

/*
=============
P_WorldEffectsFrozen

Check for lava / slime damage for frozen players
=============
*/
void P_WorldEffectsFrozen( gentity_t *ent ) {
	vec3_t point;
	int cont;

	if ( !ent->inuse ) {
		return;
	}

	point[0] = ent->r.currentOrigin[0];
	point[1] = ent->r.currentOrigin[1];
	point[2] = ent->r.currentOrigin[2] + MINS_Z + 1;
	cont = trap_PointContents( point, ent - g_entities );

	if ( cont & CONTENTS_LAVA ) {
		G_Damage( ent, NULL, NULL, NULL, NULL,
		          30, 0, MOD_LAVA );
	} else if ( cont & CONTENTS_SLIME ) {
		G_Damage( ent, NULL, NULL, NULL, NULL,
		          12, 0, MOD_SLIME );
	}
}

/*
=============
G_FrozenTouchTriggers
=============
*/
void G_FrozenTouchTriggers( gentity_t *ent ) {
	int i, num;
	int touch[MAX_GENTITIES];
	gentity_t *hit;
	trace_t trace;
	vec3_t mins, maxs;
	static vec3_t range = { 40, 40, 52 };

	if ( !ent->inuse ) {
		return;
	}

	VectorSubtract( ent->r.currentOrigin, range, mins );
	VectorAdd( ent->r.currentOrigin, range, maxs );

	num = trap_EntitiesInBox( mins, maxs, touch, MAX_GENTITIES );

	// can't use ent->absmin, because that has a one unit pad
	VectorAdd( ent->r.currentOrigin, ent->r.mins, mins );
	VectorAdd( ent->r.currentOrigin, ent->r.maxs, maxs );

	for ( i = 0; i < num; i++ ) {
		hit = &g_entities[touch[i]];

		if ( !hit->touch ) {
			continue;
		}
		if ( !( hit->r.contents & CONTENTS_TRIGGER ) ) {
			continue;
		}

		// WE ONLY CARE ABOUT TRIGGER_HURT!
		if ( hit->touch != hurt_touch ) {
			continue;
		}

		if ( !trap_EntityContact( mins, maxs, hit ) ) {
			continue;
		}

		memset( &trace, 0, sizeof( trace ) );

		if ( hit->touch ) {
			hit->touch( hit, ent, &trace );
		}
	}
}

/*
=============
G_FrozenPlayerKnockback
=============
*/
static void G_FrozenPlayerKnockback( gentity_t *frozenRemnant, int damage, vec3_t dir ) {
	int knockback = damage;
	float mass;
	vec3_t kvel;

	if ( !dir || VectorLengthSquared( dir ) < Square( 0.1f ) ) {
		return;
	}

	if ( knockback > 200 ) {
		knockback = 200;
	}
	mass = 200;

	frozenRemnant->s.pos.trType = TR_GRAVITY;
	frozenRemnant->s.pos.trTime = level.time;
	VectorCopy( frozenRemnant->r.currentOrigin, frozenRemnant->s.pos.trBase );
	frozenRemnant->s.groundEntityNum = -1;

	VectorNormalizeFast( dir );
	VectorScale( dir, 1000 * (float)knockback / mass, kvel );
	VectorAdd( frozenRemnant->s.pos.trDelta, kvel, frozenRemnant->s.pos.trDelta );
}

void G_FrozenPlayerDamage( gentity_t *targPlayer, gentity_t *targ, gentity_t *attacker,
                           gentity_t *inflictor, vec3_t dir, int damage, int mod ) {
	// client gets killed by the environment
	if ( mod == MOD_SUICIDE || mod == MOD_FALLING || mod == MOD_LAVA || mod == MOD_SLIME || mod == MOD_TRIGGER_HURT || mod == MOD_CRUSH || mod == MOD_UNKNOWN || mod == MOD_WATER || mod == MOD_TARGET_LASER || mod == MOD_TELEFRAG || mod == MOD_JUICED ) {
		// we were killed by the environment, destroy the remnant
		if ( targPlayer->frozenPlayer && targPlayer->frozenPlayer->frozenPlayer && targPlayer->frozenPlayer->frozenPlayer == targPlayer && targPlayer->frozenPlayer->die ) {
			targPlayer->frozenPlayer->die( targPlayer->frozenPlayer, inflictor, attacker, 100000, mod );
		}
		targPlayer->takedamage = qfalse;
		return;
	}
	G_FrozenPlayerKnockback( targPlayer->frozenPlayer, damage, dir );
}

/*
=============
G_ClientAcceleratedThaw
=============
*/
#define FREEZETAG_THAWRATE( thawTime ) ( (float)( 1000.0f / (float)thawTime / (float)sv_fps.integer ) / 1000.0f )
#define FREEZETAG_THAWRADIUS 125
static void G_ClientAcceleratedThaw( gentity_t *player ) {
	gclient_t *client = player->client;
	gentity_t *frozenRemnant;
	int i, e;
	gentity_t *te;
	vec3_t mins, maxs;
	vec3_t v;
	int entityList[MAX_GENTITIES];
	int numListedEntities;
	int friend = -1;

	if ( client->sess.sessionTeam == TEAM_FREE || !player->frozenPlayer || !player->frozenPlayer->frozenPlayer || player->frozenPlayer->frozenPlayer != player ) {
		return;
	}

	frozenRemnant = player->frozenPlayer;

	for ( i = 0; i < 3; ++i ) {
		mins[i] = frozenRemnant->r.currentOrigin[i] - FREEZETAG_THAWRADIUS;
		maxs[i] = frozenRemnant->r.currentOrigin[i] + FREEZETAG_THAWRADIUS;
	}

	numListedEntities = trap_EntitiesInBox( mins, maxs, entityList, MAX_GENTITIES );
	for ( e = 0; e < numListedEntities; e++ ) {
		if ( e >= MAX_CLIENTS ) {
			continue;
		}
		te = &g_entities[entityList[e]];

		if ( !te->client || te->client->sess.sessionTeam != client->sess.sessionTeam || te->client->ps.pm_type == PM_DEAD || te == player ) {
			continue;
		}

		// find the distance from the edge of the bounding box
		for ( i = 0; i < 3; i++ ) {
			if ( frozenRemnant->r.currentOrigin[i] < frozenRemnant->r.absmin[i] ) {
				v[i] = frozenRemnant->r.absmin[i] - frozenRemnant->r.currentOrigin[i];
			} else if ( frozenRemnant->r.currentOrigin[i] > frozenRemnant->r.absmax[i] ) {
				v[i] = frozenRemnant->r.currentOrigin[i] - frozenRemnant->r.absmax[i];
			} else {
				v[i] = 0;
			}
		}

		if ( VectorLengthSquared( v ) > Square( FREEZETAG_THAWRADIUS ) ) {
			continue;
		}

		friend = te - g_entities;

		if ( client->freezetag_thawedBy == -1 ||
		     client->freezetag_thawedBy == friend ) {
			break;
		}
	}
	if ( friend == -1 ) {
		client->freezetag_thawedBy = -1;
		client->freezetag_thawed = 0.0f;
		frozenRemnant->s.loopSound = 0;
		return;
	}
	frozenRemnant->s.loopSound = G_FreezeThawSound();
	client->freezetag_thawedBy = friend;
	if ( client->sess.spectatorState == SPECTATOR_FOLLOW && level.time - client->lastSpecatorSwitchTime > 1000 ) {
		client->sess.spectatorClient = friend;
		client->lastSpecatorSwitchTime = level.time;
	}
	client->freezetag_thawed += FREEZETAG_THAWRATE( g_thawTime.integer );
	if ( client->freezetag_thawed > 1.0f ) {
		client->freezetag_thawed = 1.0f;
	}
}

/*
=============
G_ClientSetFrozenState
=============
*/
void G_ClientSetFrozenState( gentity_t *ent ) {
	float progress;

	if ( !ent->client->frozen ) {
		ent->client->ps.stats[STAT_FROZENSTATE] = 0;
		return;
	}

	if ( ent->client->freezetag_thawedBy == -1 ) {
		progress = ent->client->freezetag_autoThawed;
	} else {
		progress = ent->client->freezetag_thawed;
	}

	// we pack all these things into 1 field because we're running out of fields in  EF_* and PMF_*
	ent->client->ps.stats[STAT_FROZENSTATE] = (unsigned int)( 0xff * progress ) << 2;
	ent->client->ps.stats[STAT_FROZENSTATE] |= FROZENSTATE_FROZEN;

	if ( ent->client->freezetag_thawedBy != -1 || ent->client->frozen == FROZEN_REMNANTDESTROYED ) {
		ent->client->ps.stats[STAT_FROZENSTATE] |= FROZENSTATE_THAWING;
	}
	if ( ent->frozenPlayer && ent->frozenPlayer->frozenPlayer && ent->frozenPlayer->frozenPlayer == ent ) {
		// generic1 is transmitted as a 1-byte field
		ent->frozenPlayer->s.modelindex2 = (unsigned int)( 0x7f * progress ) << 1;
		// to make the ice shell look like it's melting
		ent->frozenPlayer->s.modelindex2 |= ( ent->client->ps.stats[STAT_FROZENSTATE] & FROZENSTATE_THAWING ) ? 1 : 0;
	}
}

/*
=============
G_ClientThawNow
=============
*/
void G_ClientThawNow( gentity_t *ent, int thawedBy ) {
	ent->client->freezetag_thawedBy = thawedBy;
	ent->client->freezetag_thawed = 1.0f;
	ent->client->freezetag_autoThawed = 1.0f;
	G_ClientSetFrozenState( ent );
	if ( G_IsElimTeamGametype() ) {
		EliminationRespawnClient( ent );
		CheckTeamCount();
	} else {
		ClientRespawn( ent );
	}
	if ( thawedBy >= 0 && thawedBy < MAX_CLIENTS ) {
		gentity_t *thawingEnt = &g_entities[thawedBy];
		if ( thawingEnt->client->pers.connected == CON_CONNECTED ) {
			trap_SendServerCommand( ent - g_entities, va( "cpm \"Thawed by %s\"", thawingEnt->client->pers.netname ) );
			// adding score for thawing makes no sense for GT_TEAM
			if ( g_gametype.integer > GT_TEAM && g_ffa_gt != 1 ) {
				AddScore( thawingEnt, ent->r.currentOrigin, 1 );
			}
			thawingEnt->flags |= FL_FORCE_GESTURE;
		}
	}
}

/*
=============
G_UpdatePlayerFromFrozenRemnant
=============
*/
static void G_UpdatePlayerFromFrozenRemnant( gentity_t *player ) {
	gentity_t *frozen;
	if ( player->client->isEliminated || !player->frozenPlayer || player->frozenPlayer->frozenPlayer != player ) {
		return;
	}
	if ( g_spectateOnDeath.integer && player->client->ps.pm_type == PM_SPECTATOR ) {
		return;
	}
	frozen = player->frozenPlayer;
	VectorCopy( frozen->r.currentOrigin, player->client->ps.origin );
	VectorCopy( frozen->s.pos.trDelta, player->client->ps.velocity );
	player->client->ps.gravity = DEFAULT_GRAVITY;
	VectorCopy( frozen->r.currentOrigin, player->r.currentOrigin );
	VectorCopy( frozen->r.currentOrigin, player->s.origin );
}

/*
=============
G_ClientThaw
=============
*/
static void G_ClientThaw( gentity_t *ent ) {
	gclient_t *client = ent->client;

	if ( !g_freeze.integer || client->sess.sessionTeam == TEAM_SPECTATOR || !client->frozen || ( client->freezetag_thawed >= 1.0f || client->freezetag_autoThawed >= 1.0f ) ) {
		return;
	}

	if ( client->frozen == FROZEN_ONMAP ) {
		G_UpdateFrozenPlayer( ent );
		G_UpdatePlayerFromFrozenRemnant( ent );
		G_ClientAcceleratedThaw( ent );
		if ( g_autoThawTime.integer > 0 ) {
			client->freezetag_autoThawed += FREEZETAG_THAWRATE( g_autoThawTime.integer );
		}
	} else if ( client->frozen == FROZEN_REMNANTDESTROYED ) {
		if ( g_freezeEnvironmentalRespawnDelay.integer > 0 ) {
			client->freezetag_autoThawed += FREEZETAG_THAWRATE( g_freezeEnvironmentalRespawnDelay.integer );
		}
	} else if ( client->frozen == FROZEN_DIED ) {
		if ( g_thawTimeDied.integer > 0 ) {
			client->freezetag_autoThawed += FREEZETAG_THAWRATE( g_thawTimeDied.integer );
		}
	}

	if ( client->freezetag_autoThawed >= 1.0f ) {
		client->freezetag_autoThawed = 1.0f;
	}
	G_ClientSetFrozenState( ent );

	if ( client->freezetag_thawed >= 1.0f ) {
		G_ClientThawNow( ent, ent->client->freezetag_thawedBy );
	} else if ( client->freezetag_autoThawed >= 1.0f ) {
		G_ClientThawNow( ent, -1 );
	}
}

/*
=============
G_FreezeThawSound
=============
*/
int G_FreezeThawSound( void ) {
	if ( !g_freeze.integer ) {
		return 0;
	}
	return G_SoundIndex( "sound/player/melt.ogg" );
}

/*
===============
G_SetClientSound
===============
*/
static void G_SetClientSound( gentity_t *ent ) {
	if ( ent->s.eFlags & EF_TICKING ) {
		ent->client->ps.loopSound = G_SoundIndex( "sound/weapons/proxmine/wstbtick.wav" );
	} else if ( ent->waterlevel && ( ent->watertype & ( CONTENTS_LAVA | CONTENTS_SLIME ) ) ) {
		ent->client->ps.loopSound = level.snd_fry;
	} else {
		ent->client->ps.loopSound = 0;
	}
}

//==============================================================

/*
==============
ClientImpacts
==============
*/
static void ClientImpacts( gentity_t *ent, pmove_t *pm ) {
	int i, j;
	trace_t trace;
	gentity_t *other;

	memset( &trace, 0, sizeof( trace ) );
	for ( i = 0; i < pm->numtouch; i++ ) {
		for ( j = 0; j < i; j++ ) {
			if ( pm->touchents[j] == pm->touchents[i] ) {
				break;
			}
		}
		if ( j != i ) {
			continue; // duplicated
		}
		other = &g_entities[pm->touchents[i]];

		if ( ( ent->r.svFlags & SVF_BOT ) && ( ent->touch ) ) {
			ent->touch( ent, other, &trace );
		}

		if ( !other->touch ) {
			continue;
		}

		other->touch( other, ent, &trace );
	}
}

/*
============
G_TouchTriggers

Find all trigger entities that ent's current position touches.
Spectators will only interact with teleporters.
============
*/
void G_TouchTriggers( gentity_t *ent ) {
	int i, num;
	int touch[MAX_GENTITIES];
	gentity_t *hit;
	trace_t trace;
	vec3_t mins, maxs;
	static vec3_t range = { 40, 40, 52 };

	if ( !ent->client ) {
		return;
	}

	//ELIMINATION LMS
	// dead clients don't activate triggers! The reason our pm_spectators can't do anything
	if ( ent->client->ps.stats[STAT_HEALTH] <= 0 && ent->client->ps.pm_type != PM_SPECTATOR && ( ent->client->frozen != FROZEN_ONMAP ) ) {
		return;
	}

	VectorSubtract( ent->client->ps.origin, range, mins );
	VectorAdd( ent->client->ps.origin, range, maxs );

	num = trap_EntitiesInBox( mins, maxs, touch, MAX_GENTITIES );

	// can't use ent->absmin, because that has a one unit pad
	VectorAdd( ent->client->ps.origin, ent->r.mins, mins );
	VectorAdd( ent->client->ps.origin, ent->r.maxs, maxs );

	for ( i = 0; i < num; i++ ) {
		hit = &g_entities[touch[i]];

		if ( !hit->touch && !ent->touch ) {
			continue;
		}
		if ( !( hit->r.contents & CONTENTS_TRIGGER ) ) {
			continue;
		}

		// ignore most entities if a spectator
		if ( ( ent->client->sess.sessionTeam == TEAM_SPECTATOR ) || ent->client->ps.pm_type == PM_SPECTATOR ) {
			if ( hit->s.eType != ET_TELEPORT_TRIGGER &&
			     // this is ugly but adding a new ET_? type will
			     // most likely cause network incompatibilities
			     //We need to stop eliminated players from opening doors somewhere else /Sago007 20070814
			     hit->touch != Touch_DoorTrigger ) {
				continue;
			}
		}

		// use separate code for determining if an item is picked up
		// so you don't have to actually contact its bounding box
		if ( hit->s.eType == ET_ITEM ) {
			if ( !BG_PlayerTouchesItem( &ent->client->ps, &hit->s, level.time, g_easierPickup.integer ) ) {
				continue;
			}
		} else {
			if ( !trap_EntityContact( mins, maxs, hit ) ) {
				continue;
			}
		}

		memset( &trace, 0, sizeof( trace ) );

		if ( hit->touch ) {
			hit->touch( hit, ent, &trace );
		}

		if ( ( ent->r.svFlags & SVF_BOT ) && ( ent->touch ) ) {
			ent->touch( ent, hit, &trace );
		}
	}

	// if we didn't touch a jump pad this pmove frame
	if ( ent->client->ps.jumppad_frame != ent->client->ps.pmove_framecount ) {
		ent->client->ps.jumppad_frame = 0;
		ent->client->ps.jumppad_ent = 0;
	}
}

/*
=================
SpectatorThink
=================
*/
static void SpectatorThink( gentity_t *ent, usercmd_t *ucmd ) {
	pmove_t pm;
	gclient_t *client;

	client = ent->client;

	if ( G_IsElimTeamGametype() && client->sess.spectatorState != SPECTATOR_FOLLOW && g_elimination_lockspectator.integer > 1 && ent->client->sess.sessionTeam != TEAM_SPECTATOR ) {
		Cmd_FollowCycle_f( ent );
	}

	if ( client->sess.spectatorState != SPECTATOR_FOLLOW ) {
		client->ps.pm_type = PM_SPECTATOR;
		client->ps.speed = g_speed.value * 2; // faster than normal

		// set up for pmove
		memset( &pm, 0, sizeof( pm ) );
		pm.ps = &client->ps;
		pm.cmd = *ucmd;
		pm.tracemask = MASK_PLAYERSOLID & ~CONTENTS_BODY; // spectators can fly through bodies
		if ( g_noInvisWalls.integer ) {
			pm.tracemask &= ~CONTENTS_PLAYERCLIP;
		}
		pm.trace = trap_Trace;
		pm.pointcontents = trap_PointContents;

		// perform a pmove
		Pmove( &pm );
		// save results of pmove
		VectorCopy( client->ps.origin, ent->s.origin );

		G_TouchTriggers( ent );
		trap_UnlinkEntity( ent );
	}

	client->oldbuttons = client->buttons;
	client->buttons = ucmd->buttons;

	//KK-OAX Changed to keep followcycle functional
	// attack button cycles through spectators
	if ( ( client->buttons & BUTTON_ATTACK ) && !( client->oldbuttons & BUTTON_ATTACK ) ) {
		Cmd_FollowCycle_f( ent );
	}

	if ( ( client->buttons & BUTTON_USE_HOLDABLE ) && !( client->oldbuttons & BUTTON_USE_HOLDABLE ) ) {
		if ( G_IsElimTeamGametype() &&
		     g_elimination_lockspectator.integer > 1 &&
		     ent->client->sess.sessionTeam != TEAM_SPECTATOR ) {
			return;
		}
		StopFollowing( ent );
	}
}

/*
=================
ClientInactivityTimer

Returns qfalse if the client is dropped
=================
*/
static qboolean ClientInactivityTimer( gclient_t *client ) {
	if ( !g_inactivity.integer ) {
		// give everyone some time, so if the operator sets g_inactivity during
		// gameplay, everyone isn't kicked
		client->inactivityTime = level.time + 60 * 1000;
		client->inactivityWarning = qfalse;
	} else if ( client->pers.cmd.forwardmove ||
	            client->pers.cmd.rightmove ||
	            client->pers.cmd.upmove ||
	            ( client->pers.cmd.buttons & BUTTON_ATTACK ) ) {
		client->inactivityTime = level.time + g_inactivity.integer * 1000;
		client->inactivityWarning = qfalse;
	} else if ( !client->pers.localClient ) {
		if ( level.time > client->inactivityTime ) {
			trap_DropClient( client - level.clients, "Dropped due to inactivity" );
			return qfalse;
		}
		if ( level.time > client->inactivityTime - 10000 && !client->inactivityWarning ) {
			client->inactivityWarning = qtrue;
			trap_SendServerCommand( client - level.clients, "cp \"Ten seconds until inactivity drop!\n\"" );
		}
	}
	return qtrue;
}

/*
==================
ClientTimerActions

Actions that happen once a second
==================
*/
static void ClientTimerActions( gentity_t *ent, int msec ) {
	gclient_t *client;
	int maxHealth;

	client = ent->client;
	client->timeResidual += msec;

	while ( client->timeResidual >= 1000 ) {
		client->timeResidual -= 1000;

		if ( !client->ps.powerups[PW_GUARD] && !client->ps.powerups[PW_JUGGERNAUT] && client->ps.stats[STAT_MAX_HEALTH] > 100 ) {
			char userinfo[MAX_INFO_STRING];
			float handicap;

			trap_GetUserinfo( ent->s.clientNum, userinfo, sizeof( userinfo ) );
			handicap = atoi( Info_ValueForKey( userinfo, "handicap" ) );
			if ( handicap <= 0.0f || handicap > 100.0f ) {
				handicap = 100.0f;
			}
			client->ps.stats[STAT_MAX_HEALTH] = handicap;
			client->pers.maxHealth = handicap;
		}

		//Stop in elimination!!!
		if ( client->ps.pm_flags & PMF_ELIMWARMUP )
			continue;

		// regenerate
		if ( bg_itemlist[client->ps.stats[STAT_PERSISTANT_POWERUP]].giTag == PW_GUARD ) {
			maxHealth = client->ps.stats[STAT_MAX_HEALTH] / 2;
		} else if ( client->ps.powerups[PW_REGEN] ) {
			maxHealth = client->ps.stats[STAT_MAX_HEALTH];
		} else {
			maxHealth = 0;
		}
		if ( maxHealth ) {
			if ( ent->health < maxHealth ) {
				ent->health += 15;
				if ( ent->health > maxHealth * 1.1 ) {
					ent->health = maxHealth * 1.1;
				}
				G_AddEvent( ent, EV_POWERUP_REGEN, 0 );
			} else if ( ent->health < maxHealth * 2 ) {
				ent->health += 5;
				if ( ent->health > maxHealth * 2 ) {
					ent->health = maxHealth * 2;
				}
				G_AddEvent( ent, EV_POWERUP_REGEN, 0 );
			}
		} else {
			// count down health when over max
			if ( ent->health > client->ps.stats[STAT_MAX_HEALTH] ) {
				ent->health--;
			}
			//Start killing players in LMS, if we are in overtime
			if ( g_elimination_roundtime.integer && g_gametype.integer == GT_LMS && TeamHealthCount( -1, TEAM_FREE ) != ent->health && ( level.roundNumber == level.roundNumberStarted ) && ( level.time >= level.roundStartTime + 1000 * g_elimination_roundtime.integer ) ) {
				ent->damage = 5;
				G_Damage( ent, NULL, NULL, NULL, NULL,
				          ent->damage, DAMAGE_NO_ARMOR, MOD_UNKNOWN );
			} else if ( ent->health < client->ps.stats[STAT_MAX_HEALTH] ) {
				ent->health += g_regen.integer;
				if ( ent->health > client->ps.stats[STAT_MAX_HEALTH] )
					ent->health = client->ps.stats[STAT_MAX_HEALTH];
			}
		}

		// count down armor when over max
		if ( client->ps.stats[STAT_ARMOR] > client->ps.stats[STAT_MAX_HEALTH] ) {
			client->ps.stats[STAT_ARMOR]--;
		}

		if ( g_gametype.integer == GT_POSSESSION && ent->health > 0 && client->ps.powerups[PW_NEUTRALFLAG] ) {
			AddScore( ent, ent->client->ps.origin, 1 );
			G_LogPrintf( "POS: %i %i: %s^7 scored a point\n", ent->s.number, 1, client->pers.netname );
		}
	}
	if ( bg_itemlist[client->ps.stats[STAT_PERSISTANT_POWERUP]].giTag == PW_AMMOREGEN ) {
		int w, max, inc, t, i;
		int weapList[] = { WP_MACHINEGUN, WP_SHOTGUN, WP_GRENADE_LAUNCHER, WP_ROCKET_LAUNCHER, WP_LIGHTNING, WP_RAILGUN, WP_PLASMAGUN, WP_BFG, WP_NAILGUN, WP_PROX_LAUNCHER, WP_CHAINGUN };
		int weapCount = sizeof( weapList ) / sizeof( int );
		//
		for ( i = 0; i < weapCount; i++ ) {
			w = weapList[i];

			switch ( w ) {
				case WP_MACHINEGUN:
					max = 50;
					inc = 4;
					t = 1000;
					break;
				case WP_SHOTGUN:
					max = 10;
					inc = 1;
					t = 1500;
					break;
				case WP_GRENADE_LAUNCHER:
					max = 10;
					inc = 1;
					t = 2000;
					break;
				case WP_ROCKET_LAUNCHER:
					max = 10;
					inc = 1;
					t = 1750;
					break;
				case WP_LIGHTNING:
					max = 50;
					inc = 5;
					t = 1500;
					break;
				case WP_RAILGUN:
					max = 10;
					inc = 1;
					t = 1750;
					break;
				case WP_PLASMAGUN:
					max = 50;
					inc = 5;
					t = 1500;
					break;
				case WP_BFG:
					max = 10;
					inc = 1;
					t = 4000;
					break;
				case WP_NAILGUN:
					max = 10;
					inc = 1;
					t = 1250;
					break;
				case WP_PROX_LAUNCHER:
					max = 5;
					inc = 1;
					t = 2000;
					break;
				case WP_CHAINGUN:
					max = 100;
					inc = 5;
					t = 1000;
					break;
				default:
					max = 0;
					inc = 0;
					t = 1000;
					break;
			}
			client->ammoTimes[w] += msec;
			if ( client->ps.ammo[w] >= max ) {
				client->ammoTimes[w] = 0;
			}
			if ( client->ammoTimes[w] >= t ) {
				while ( client->ammoTimes[w] >= t )
					client->ammoTimes[w] -= t;
				client->ps.ammo[w] += inc;
				if ( client->ps.ammo[w] > max ) {
					client->ps.ammo[w] = max;
				}
			}
		}
	}
}

/*
====================
ClientIntermissionThink
====================
*/
static void ClientIntermissionThink( gclient_t *client ) {
	client->ps.eFlags &= ~EF_TALK;
	client->ps.eFlags &= ~EF_FIRING;

	// the level will exit when everyone wants to or after timeouts

	if ( g_entities[client->ps.clientNum].r.svFlags & SVF_BOT )
		return; //Bots cannot mark themself as ready

	// swap and latch button actions
	client->oldbuttons = client->buttons;
	client->buttons = client->pers.cmd.buttons;
	if ( client->buttons & ( BUTTON_ATTACK | BUTTON_USE_HOLDABLE ) & ( client->oldbuttons ^ client->buttons ) ) {
		// this used to be an ^1 but once a player says ready, it should stick
		client->readyToExit = 1;
	}
}

/*
================
ClientEvents

Events will be passed on to the clients for presentation,
but any server game effects are handled here
================
*/
static void ClientEvents( gentity_t *ent, int oldEventSequence ) {
	int i, j;
	int event;
	gclient_t *client;
	int damage;
	vec3_t origin, angles;
	gitem_t *item;
	gentity_t *drop;

	client = ent->client;

	if ( oldEventSequence < client->ps.eventSequence - MAX_PS_EVENTS ) {
		oldEventSequence = client->ps.eventSequence - MAX_PS_EVENTS;
	}
	for ( i = oldEventSequence; i < client->ps.eventSequence; i++ ) {
		event = client->ps.events[i & ( MAX_PS_EVENTS - 1 )];

		switch ( event ) {
			case EV_FALL_MEDIUM:
			case EV_FALL_FAR:
				if ( ent->s.eType != ET_PLAYER ) {
					break; // not in the player model
				}
				if ( g_dmflags.integer & DF_NO_FALLING ) {
					break;
				}
				if ( event == EV_FALL_FAR ) {
					damage = 10;
				} else {
					damage = 5;
				}
				ent->pain_debounce_time = level.time + 200; // no normal pain sound
				G_Damage( ent, NULL, NULL, NULL, NULL, damage, 0, MOD_FALLING );
				break;

			case EV_FIRE_WEAPON:
				FireWeapon( ent );
				break;

			case EV_USE_ITEM1: // teleporter
				// drop flags in CTF
				item = NULL;
				j = 0;

				if ( ent->client->ps.powerups[PW_REDFLAG] ) {
					item = BG_FindItemForPowerup( PW_REDFLAG );
					j = PW_REDFLAG;
				} else if ( ent->client->ps.powerups[PW_BLUEFLAG] ) {
					item = BG_FindItemForPowerup( PW_BLUEFLAG );
					j = PW_BLUEFLAG;
				} else if ( ent->client->ps.powerups[PW_NEUTRALFLAG] ) {
					item = BG_FindItemForPowerup( PW_NEUTRALFLAG );
					j = PW_NEUTRALFLAG;
				}

				if ( item ) {
					drop = Drop_Item( ent, item, 0 );
					// decide how many seconds it has left
					drop->count = ( ent->client->ps.powerups[j] - level.time ) / 1000;
					if ( drop->count < 1 ) {
						drop->count = 1;
					}

					ent->client->ps.powerups[j] = 0;
				}

				if ( g_gametype.integer == GT_HARVESTER ) {
					if ( ent->client->ps.generic1 > 0 ) {
						if ( ent->client->sess.sessionTeam == TEAM_RED ) {
							item = BG_FindItem( "Blue Cube" );
						} else {
							item = BG_FindItem( "Red Cube" );
						}
						if ( item ) {
							for ( j = 0; j < ent->client->ps.generic1; j++ ) {
								drop = Drop_Item( ent, item, 0 );
								if ( ent->client->sess.sessionTeam == TEAM_RED ) {
									drop->spawnflags = TEAM_BLUE;
								} else {
									drop->spawnflags = TEAM_RED;
								}
							}
						}
						ent->client->ps.generic1 = 0;
					}
				}
				SelectSpawnPoint( ent->client->ps.origin, origin, angles, 0 );
				TeleportPlayer( ent, origin, angles );
				break;

			case EV_USE_ITEM2: // medkit
				ent->health = ent->client->ps.stats[STAT_MAX_HEALTH] + 25;

				break;

			case EV_USE_ITEM3: // kamikaze
				// make sure the invulnerability is off
				ent->client->invulnerabilityTime = 0;
				// start the kamikze
				G_StartKamikaze( ent );
				break;

			case EV_USE_ITEM4: // portal
				if ( ent->client->portalID ) {
					DropPortalSource( ent );
				} else {
					DropPortalDestination( ent );
				}
				break;
			case EV_USE_ITEM5: // invulnerability
				ent->client->invulnerabilityTime = level.time + 10000;
				break;

			default:
				break;
		}
	}
}

/*
==============
StuckInOtherClient
==============
*/
static int StuckInOtherClient( gentity_t *ent ) {
	int i;
	gentity_t *ent2;

	ent2 = &g_entities[0];
	for ( i = 0; i < MAX_CLIENTS; i++, ent2++ ) {
		if ( ent2 == ent ) {
			continue;
		}
		if ( !ent2->inuse ) {
			continue;
		}
		if ( !ent2->client ) {
			continue;
		}
		if ( ent2->health <= 0 ) {
			continue;
		}
		//
		if ( ent2->r.absmin[0] > ent->r.absmax[0] )
			continue;
		if ( ent2->r.absmin[1] > ent->r.absmax[1] )
			continue;
		if ( ent2->r.absmin[2] > ent->r.absmax[2] )
			continue;
		if ( ent2->r.absmax[0] < ent->r.absmin[0] )
			continue;
		if ( ent2->r.absmax[1] < ent->r.absmin[1] )
			continue;
		if ( ent2->r.absmax[2] < ent->r.absmin[2] )
			continue;
		return qtrue;
	}
	return qfalse;
}

void BotTestSolid( vec3_t origin );

/*
==============
SendPendingPredictableEvents
==============
*/
static void SendPendingPredictableEvents( playerState_t *ps ) {
	gentity_t *t;
	int event, seq;
	int extEvent, number;

	// if there are still events pending
	if ( ps->entityEventSequence < ps->eventSequence ) {
		// create a temporary entity for this event which is sent to everyone
		// except the client who generated the event
		seq = ps->entityEventSequence & ( MAX_PS_EVENTS - 1 );
		event = ps->events[seq] | ( ( ps->entityEventSequence & 3 ) << 8 );
		// set external event to zero before calling BG_PlayerStateToEntityState
		extEvent = ps->externalEvent;
		ps->externalEvent = 0;
		// create temporary entity for event
		t = G_TempEntity( ps->origin, event );
		number = t->s.number;
		BG_PlayerStateToEntityState( ps, &t->s, qtrue );
		t->s.number = number;
		t->s.eType = ET_EVENTS + event;
		t->s.eFlags |= EF_PLAYER_EVENT;
		t->s.otherEntityNum = ps->clientNum;
		// send to everyone except the client who generated the event
		t->r.svFlags |= SVF_NOTSINGLECLIENT;
		t->r.singleClient = ps->clientNum;
		// set back external event
		ps->externalEvent = extEvent;
	}
}

/*
==============
ClientThink

This will be called once for each client frame, which will
usually be a couple times for each server frame on fast clients.

If "g_synchronousClients 1" is set, this will be called exactly
once for each server frame, which makes for smooth demo recording.
==============
*/
static void ClientThink_real( gentity_t *ent ) {
	gclient_t *client;
	pmove_t pm;
	int oldEventSequence;
	int msec;
	usercmd_t *ucmd;

	client = ent->client;

	// don't think if the client is not yet connected (and thus not yet spawned in)
	if ( client->pers.connected != CON_CONNECTED ) {
		return;
	}

	if ( !g_broadcastClients.integer || client->sess.sessionTeam == TEAM_SPECTATOR || ( ( client->isEliminated || client->ps.stats[STAT_HEALTH] <= 0 ) && client->frozen != FROZEN_ONMAP ) ) {
		ent->r.svFlags &= ~SVF_BROADCAST;
	} else {
		ent->r.svFlags |= SVF_BROADCAST;
	}

	// mark the time, so the connection sprite can be removed
	ucmd = &ent->client->pers.cmd;

	// sanity check the command time to prevent speedup cheating
	if ( ucmd->serverTime > level.time + 200 ) {
		ucmd->serverTime = level.time + 200;
	} else if ( ucmd->serverTime < level.time - 1000 ) {
		ucmd->serverTime = level.time - 1000;
	}

	//Here comes the unlagged bit!
	//unlagged - backward reconciliation #4
	// frameOffset should be about the number of milliseconds into a frame
	// this command packet was received, depending on how fast the server
	// does a G_RunFrame()
	client->frameOffset = trap_Milliseconds() - level.frameStartTime;
	//unlagged - backward reconciliation #4

	//unlagged - true ping
	// save the estimated ping in a queue for averaging later

	// we use level.previousTime to account for 50ms lag correction
	// besides, this will turn out numbers more like what players are used to
	client->pers.pingsamples[client->pers.samplehead] = level.previousTime + client->frameOffset - ucmd->serverTime;
	client->pers.samplehead++;
	if ( client->pers.samplehead >= NUM_PING_SAMPLES ) {
		client->pers.samplehead -= NUM_PING_SAMPLES;
	}

	// initialize the real ping
	if ( g_truePing.integer ) {
		int i, sum = 0;

		// get an average of the samples we saved up
		for ( i = 0; i < NUM_PING_SAMPLES; i++ ) {
			sum += client->pers.pingsamples[i];
		}

		client->pers.realPing = sum / NUM_PING_SAMPLES;
	} else {
		// if g_truePing is off, use the normal ping
		client->pers.realPing = client->ps.ping;
	}
	//unlagged - true ping

	//unlagged - backward reconciliation #4
	// save the command time *before* pmove_fixed messes with the serverTime,
	// and *after* lag simulation messes with it :)
	// attackTime will be used for backward reconciliation later (time shift)
	client->attackTime = ucmd->serverTime;
	//unlagged - backward reconciliation #4

	//unlagged - smooth clients #1
	// keep track of this for later - we'll use this to decide whether or not
	// to send extrapolated positions for this client
	client->lastUpdateFrame = level.framenum;
	//unlagged - smooth clients #1

	//unlagged - true ping
	// make sure the true ping is over 0 - with cl_timenudge it can be less
	if ( client->pers.realPing < 0 ) {
		client->pers.realPing = 0;
	}
	//unlagged - true ping

	if ( pmove_msec.integer < 8 ) {
		trap_Cvar_SetValue( "pmove_msec", 8 );
	} else if ( pmove_msec.integer > 33 ) {
		trap_Cvar_SetValue( "pmove_msec", 33 );
	}

	if ( pmove_fixed.integer || client->pers.pmoveFixed ) {
		ucmd->serverTime = ( ( ucmd->serverTime + pmove_msec.integer - 1 ) / pmove_msec.integer ) * pmove_msec.integer;
	}

	msec = ucmd->serverTime - client->ps.commandTime;
	// following others may result in bad times, but we still want
	// to check for follow toggles
	if ( msec < 1 && client->sess.spectatorState != SPECTATOR_FOLLOW ) {
		return;
	}
	if ( msec > 200 ) {
		msec = 200;
	}

	//
	// check for exiting intermission
	//
	if ( level.intermissiontime ) {
		ClientIntermissionThink( client );
		return;
	}

	// spectators don't do much
	if ( ( client->sess.sessionTeam == TEAM_SPECTATOR ) || client->isEliminated ) {
		if ( client->sess.spectatorState == SPECTATOR_SCOREBOARD ) {
			return;
		}
		SpectatorThink( ent, ucmd );
		return;
	}

	// check for inactivity timer, but never drop the local client of a non-dedicated server
	if ( !ClientInactivityTimer( client ) ) {
		return;
	}

	// clear the rewards if time
	if ( level.time > client->rewardTime ) {
		client->ps.eFlags &= ~( EF_AWARD_IMPRESSIVE | EF_AWARD_EXCELLENT | EF_AWARD_GAUNTLET | EF_AWARD_ASSIST | EF_AWARD_DEFEND | EF_AWARD_CAP | EF_AWARD_HEADSHOT );
	}

	// clear the smileys if time
	if ( level.time > client->smileyTime ) {
		client->ps.generic1 &= ~( GEN_SMILEY_HAPPY | GEN_SMILEY_SAD | GEN_SMILEY_ANGRY | GEN_SMILEY_MOON );
	}

	if ( client->noclip ) {
		client->ps.pm_type = PM_NOCLIP;
	} else if ( client->ps.stats[STAT_HEALTH] <= 0 ) {
		if ( !( ent->r.svFlags & SVF_BOT ) && g_spectateOnDeath.integer && level.time - client->deathTime > 1700 ) {
			if ( client->ps.pm_type != PM_SPECTATOR ) {
				BG_PlayerStateToEntityState( &client->ps, &ent->s, qtrue );
				CopyToBodyQue( ent );
			}
			client->ps.pm_type = PM_SPECTATOR;
		} else {
			client->ps.pm_type = PM_DEAD;
		}
	} else {
		client->ps.pm_type = PM_NORMAL;
	}

	client->ps.gravity = g_gravity.value * g_gravityModifier.value;

	// set speed
	client->ps.speed = g_speed.value;

	if ( bg_itemlist[client->ps.stats[STAT_PERSISTANT_POWERUP]].giTag == PW_SCOUT ) {
		client->ps.speed *= 1.5;
	} else if ( client->ps.powerups[PW_HASTE] ) {
		client->ps.speed *= 1.3;
	}

	// Let go of the hook if we aren't firing
	if ( !client->hookhasbeenfired && client->ps.weapon == WP_GRAPPLING_HOOK &&
	     client->hook && !( ucmd->buttons & BUTTON_ATTACK ) ) {
		Weapon_HookFree( client->hook );
	}

	// set up for pmove
	oldEventSequence = client->ps.eventSequence;

	memset( &pm, 0, sizeof( pm ) );

	// check for the hit-scan gauntlet, don't let the action
	// go through as an attack unless it actually hits something
	if ( client->ps.weapon == WP_GAUNTLET && !( ucmd->buttons & BUTTON_TALK ) &&
	     ( ucmd->buttons & BUTTON_ATTACK ) && client->ps.weaponTime <= 0 ) {
		pm.gauntletHit = CheckGauntletAttack( ent );
	}

	if ( ent->flags & FL_FORCE_GESTURE ) {
		ent->flags &= ~FL_FORCE_GESTURE;
		ent->client->pers.cmd.buttons |= BUTTON_GESTURE;
	}

	// check for invulnerability expansion before doing the Pmove
	if ( client->ps.powerups[PW_INVULNERABILITY] ) {
		if ( !( client->ps.pm_flags & PMF_INVULEXPAND ) ) {
			vec3_t mins = { -42, -42, -42 };
			vec3_t maxs = { 42, 42, 42 };
			vec3_t oldmins, oldmaxs;

			VectorCopy( ent->r.mins, oldmins );
			VectorCopy( ent->r.maxs, oldmaxs );
			// expand
			VectorCopy( mins, ent->r.mins );
			VectorCopy( maxs, ent->r.maxs );
			trap_LinkEntity( ent );
			// check if this would get anyone stuck in this player
			if ( !StuckInOtherClient( ent ) ) {
				// set flag so the expanded size will be set in PM_CheckDuck
				client->ps.pm_flags |= PMF_INVULEXPAND;
			}
			// set back
			VectorCopy( oldmins, ent->r.mins );
			VectorCopy( oldmaxs, ent->r.maxs );
			trap_LinkEntity( ent );
		}
	}

	pm.ps = &client->ps;
	pm.cmd = *ucmd;
	if ( ( pm.ps->pm_type == PM_DEAD && ent->client->frozen != FROZEN_ONMAP ) || ( g_spectateOnDeath.integer && pm.ps->pm_type == PM_SPECTATOR ) ) {
		pm.tracemask = MASK_PLAYERSOLID & ~CONTENTS_BODY;
	} else if ( ent->r.svFlags & SVF_BOT ) {
		pm.tracemask = MASK_PLAYERSOLID | CONTENTS_BOTCLIP;
	} else {
		pm.tracemask = MASK_PLAYERSOLID;
	}
	if ( g_noInvisWalls.integer ) {
		pm.tracemask &= ~CONTENTS_PLAYERCLIP;
	}
	pm.trace = trap_Trace;
	pm.pointcontents = trap_PointContents;
	pm.debugLevel = g_debugMove.integer;
	pm.noFootsteps = ( g_dmflags.integer & DF_NO_FOOTSTEPS ) > 0;

	pm.pmove_fixed = pmove_fixed.integer | client->pers.pmoveFixed;
	pm.pmove_msec = pmove_msec.integer;
	pm.pmove_float = pmove_float.integer;
	pm.pmove_flags = g_dmflags.integer;

	//OmegA
	pm.chaos = g_chaos.integer;
	pm.fastSwitch = g_fastSwitch.integer;
	pm.guidedRockets = g_guidedRockets.integer;
	pm.juggernautScale = g_juggernautScale.value;
	pm.noInvisWalls = g_noInvisWalls.integer;
	pm.railgunFireRate = g_railgunFireRate.integer;
	pm.regularFootsteps = g_regularFootsteps.integer;
	pm.rocketFireRate = g_rocketFireRate.integer;
	pm.slickGround = g_slickGround.integer;
	pm.pmove_aircontrol = pmove_aircontrol.integer;
	pm.pmove_autohop = pmove_autohop.integer;
	pm.pmove_doublejump = pmove_doublejump.integer;
	pm.pmove_jetpack = pmove_jetpack.integer;
	pm.pmove_overbounce = pmove_overbounce.integer;
	pm.pmove_walljump = pmove_walljump.integer;

	VectorCopy( client->ps.origin, client->oldOrigin );

	Pmove( &pm );

	// save results of pmove
	if ( ent->client->ps.eventSequence != oldEventSequence ) {
		ent->eventTime = level.time;
	}
	//unlagged - smooth clients #2
	BG_PlayerStateToEntityState( &ent->client->ps, &ent->s, qtrue );
	//unlagged - smooth clients #2
	SendPendingPredictableEvents( &ent->client->ps );

	if ( !client->hookhasbeenfired && !( ent->client->ps.eFlags & EF_FIRING ) ) {
		client->fireHeld = qfalse; // for grapple
	}

	if ( g_grapple.integer && g_offhandgrapple.integer &&
	     ( pm.cmd.buttons & BUTTON_GRAPPLE ) &&
	     ent->client->ps.pm_type == PM_NORMAL &&
	     !ent->client->hookhasbeenfired ) {
		Weapon_GrapplingHook_Fire( ent );
		ent->client->hookhasbeenfired = qtrue;
	}
	if ( !( pm.cmd.buttons & BUTTON_GRAPPLE ) &&
	     ent->client->hookhasbeenfired ) {
		ent->client->fireHeld = qfalse;
		ent->client->hookhasbeenfired = qfalse;
	}
	if ( client->hook && client->fireHeld == qfalse ) {
		Weapon_HookFree( client->hook );
	}

	if ( client->ps.weapon == WP_SHOTGUN && client->ps.pm_type == PM_NORMAL ) {
		if ( !client->lasersight ) {
			Laser_Gen( ent, 1 );
			client->lasersight->count = 1;
		}
	} else if ( client->lasersight && client->lasersight->count ) {
		G_FreeEntity( client->lasersight );
		client->lasersight = NULL;
	}

	// use the snapped origin for linking so it matches client predicted versions
	VectorCopy( ent->s.pos.trBase, ent->r.currentOrigin );

	VectorCopy( pm.mins, ent->r.mins );
	VectorCopy( pm.maxs, ent->r.maxs );

	ent->waterlevel = pm.waterlevel;
	ent->watertype = pm.watertype;

	// execute client events
	ClientEvents( ent, oldEventSequence );

	// link entity now, after any personal teleporters have been used
	trap_LinkEntity( ent );
	if ( !ent->client->noclip ) {
		G_TouchTriggers( ent );
	}

	// NOTE: now copy the exact origin over otherwise clients can be snapped into solid
	VectorCopy( ent->client->ps.origin, ent->r.currentOrigin );

	//test for solid areas in the AAS file
	BotTestAAS( ent->r.currentOrigin );

	// touch other objects
	ClientImpacts( ent, &pm );

	// save results of triggers and client events
	if ( ent->client->ps.eventSequence != oldEventSequence ) {
		ent->eventTime = level.time;
	}

	// swap and latch button actions
	client->oldbuttons = client->buttons;
	client->buttons = ucmd->buttons;
	client->latched_buttons |= client->buttons & ~client->oldbuttons;

	// check for respawning
	if ( client->ps.stats[STAT_HEALTH] <= 0 ) {
		// wait for the attack button to be pressed
		// forcerespawn is to prevent users from waiting out powerups
		// In Last man standing, we force a quick respawn, since
		// the player must be able to loose health
		// pressing attack or use is the normal respawn method
		if ( level.warmupTime ) {
			ClientRespawn( ent );
		}
		if ( g_forcespectator.integer > 0 ) {
			if ( !( ent->r.svFlags & SVF_BOT ) && level.time - client->respawnTime > g_forcespectator.integer * 1000 ) {
				client->sess.sessionTeam = TEAM_SPECTATOR;
			}
		}
		if ( ( ( level.time > client->respawnTime ) && ( !g_freeze.integer || G_IsFrozenPlayerFinalized( ent ) ) ) &&
		     ( ( ( g_forcerespawn.integer > 0 ) &&
		         ( level.time - client->respawnTime > g_forcerespawn.integer * 1000 ) ) ||
		       ( G_IsElimGametype() &&
		         ( level.time - client->respawnTime > 0 ) ) ||
		       ( ucmd->buttons & ( BUTTON_ATTACK | BUTTON_USE_HOLDABLE ) ) ) ) {

			ClientRespawn( ent );
		}
		return;
	}

	if ( pm.waterlevel <= 1 && pm.ps->groundEntityNum != ENTITYNUM_NONE && client->lastSentFlyingTime + 500 > level.time ) {
		if ( !( pm.ps->pm_flags & PMF_TIME_KNOCKBACK ) ) {
			client->lastSentFlying = -1;
		}
	}

	// perform once-a-second actions
	ClientTimerActions( ent, msec );
}

/*
==================
ClientThink

A new command has arrived from the client
==================
*/
void ClientThink( int clientNum ) {
	gentity_t *ent;

	ent = g_entities + clientNum;
	trap_GetUsercmd( clientNum, &ent->client->pers.cmd );

	if ( !( ent->r.svFlags & SVF_BOT ) && !g_synchronousClients.integer ) {
		ClientThink_real( ent );
	}
}

/*
==================
G_RunClient
==================
*/
void G_RunClient( gentity_t *ent ) {
	if ( !( ent->r.svFlags & SVF_BOT ) && !g_synchronousClients.integer ) {
		return;
	}
	ent->client->pers.cmd.serverTime = level.time;
	ClientThink_real( ent );
}

/*
==================
SpectatorClientEndFrame
==================
*/
static void SpectatorClientEndFrame( gentity_t *ent ) {
	gclient_t *cl;
	int i, preservedScore[MAX_PERSISTANT]; //for keeping in elimination
	int frozenState;

	// if we are doing a chase cam or a remote view, grab the latest info
	if ( ent->client->sess.spectatorState == SPECTATOR_FOLLOW ) {
		int clientNum, flags;

		clientNum = ent->client->sess.spectatorClient;

		// team follow1 and team follow2 go to whatever clients are playing
		if ( clientNum == -1 ) {
			clientNum = level.follow1;
		} else if ( clientNum == -2 ) {
			clientNum = level.follow2;
		}
		if ( clientNum >= 0 ) {
			cl = &level.clients[clientNum];
			if ( cl->pers.connected == CON_CONNECTED && cl->sess.sessionTeam != TEAM_SPECTATOR ) {
				flags = ( cl->ps.eFlags & ~( EF_VOTED | EF_TEAMVOTED ) ) | ( ent->client->ps.eFlags & ( EF_VOTED | EF_TEAMVOTED ) );
				//this is here LMS/Elimination goes wrong with player follow
				if ( ent->client->sess.sessionTeam != TEAM_SPECTATOR ) {
					frozenState = ent->client->ps.stats[STAT_FROZENSTATE];
					for ( i = 0; i < MAX_PERSISTANT; i++ )
						preservedScore[i] = ent->client->ps.persistant[i];
					ent->client->ps = cl->ps;
					for ( i = 0; i < MAX_PERSISTANT; i++ )
						ent->client->ps.persistant[i] = preservedScore[i];
					ent->client->ps.stats[STAT_FROZENSTATE] = frozenState;
				} else
					ent->client->ps = cl->ps;
				ent->client->ps.pm_flags |= PMF_FOLLOW;
				ent->client->ps.eFlags = flags;
				return;
			} else {
				// drop them to free spectators unless they are dedicated camera followers
				if ( ent->client->sess.spectatorClient >= 0 ) {
					ent->client->sess.spectatorState = SPECTATOR_FREE;
					ClientBegin( ent->client - level.clients );
				}
			}
		}
	}

	if ( ent->client->sess.spectatorState == SPECTATOR_SCOREBOARD ) {
		ent->client->ps.pm_flags |= PMF_SCOREBOARD;
	} else {
		ent->client->ps.pm_flags &= ~PMF_SCOREBOARD;
	}
}

/*
==============
ClientEndFrame

Called at the end of each server frame for each connected client
A fast client will have multiple ClientThink for each ClientEdFrame,
while a slow client may have multiple ClientEndFrame between ClientThink.
==============
*/
void ClientEndFrame( gentity_t *ent ) {
	int i;

	//unlagged - smooth clients #1
	int frames;
	//unlagged - smooth clients #1

	// thaw out frozen players (g_freeze)
	if ( g_freeze.integer ) {
		G_ClientThaw( ent );
		if ( ent->client->frozen == FROZEN_ONMAP && !ent->client->isEliminated ) {
			trap_UnlinkEntity( ent );
			return;
		}
	}

	if ( ( ent->client->sess.sessionTeam == TEAM_SPECTATOR ) || ent->client->isEliminated ) {
		SpectatorClientEndFrame( ent );
		return;
	}

	// turn off any expired powerups
	for ( i = 0; i < MAX_POWERUPS; i++ ) {
		if ( ent->client->ps.powerups[i] < level.time ) {
			ent->client->ps.powerups[i] = 0;
		}
	}

	// set powerup for player animation
	if ( bg_itemlist[ent->client->ps.stats[STAT_PERSISTANT_POWERUP]].giTag == PW_GUARD ) {
		ent->client->ps.powerups[PW_GUARD] = level.time;
	}
	if ( bg_itemlist[ent->client->ps.stats[STAT_PERSISTANT_POWERUP]].giTag == PW_SCOUT ) {
		ent->client->ps.powerups[PW_SCOUT] = level.time;
	}
	if ( bg_itemlist[ent->client->ps.stats[STAT_PERSISTANT_POWERUP]].giTag == PW_DOUBLER ) {
		ent->client->ps.powerups[PW_DOUBLER] = level.time;
	}
	if ( bg_itemlist[ent->client->ps.stats[STAT_PERSISTANT_POWERUP]].giTag == PW_AMMOREGEN ) {
		ent->client->ps.powerups[PW_AMMOREGEN] = level.time;
	}
	if ( ent->client->invulnerabilityTime > level.time ) {
		ent->client->ps.powerups[PW_INVULNERABILITY] = level.time;
	}

	//
	// If the end of unit layout is displayed, don't give
	// the player any normal movement attributes
	//
	if ( level.intermissiontime ) {
		return;
	}

	// burn from lava, etc
	P_WorldEffects( ent );

	// apply all the damage taken this frame
	P_DamageFeedback( ent );

	ent->client->ps.stats[STAT_HEALTH] = ent->health; // FIXME: get rid of ent->health...

	G_SetClientSound( ent );

	BG_PlayerStateToEntityState( &ent->client->ps, &ent->s, qtrue );
	SendPendingPredictableEvents( &ent->client->ps );

	//unlagged - smooth clients #1
	// mark as not missing updates initially
	ent->client->ps.eFlags &= ~EF_CONNECTION;

	// see how many frames the client has missed
	frames = level.framenum - ent->client->lastUpdateFrame - 1;

	// don't extrapolate more than two frames
	if ( frames > 2 ) {
		frames = 2;

		// if they missed more than two in a row, show the phone jack
		ent->client->ps.eFlags |= EF_CONNECTION;
		ent->s.eFlags |= EF_CONNECTION;
	}

	// did the client miss any frames?
	if ( frames > 0 && g_smoothClients.integer ) {
		// yep, missed one or more, so extrapolate the player's movement
		G_PredictPlayerMove( ent, (float)frames / sv_fps.integer );
		// save network bandwidth
		SnapVector( ent->s.pos.trBase );
	}
	//unlagged - smooth clients #1

	//unlagged - backward reconciliation #1
	// store the client's position for backward reconciliation later
	G_StoreHistory( ent );
	//unlagged - backward reconciliation #1
}
