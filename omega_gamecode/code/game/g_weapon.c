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
// g_weapon.c
// perform the server side effects of a weapon firing

#include "g_local.h"

static float s_quadFactor;
static vec3_t s_forward, s_right, s_up;
static vec3_t muzzle;
static vec3_t muzzle_origin; // for hitscan weapon trace

#define NUM_NAILSHOTS 15
#define MAX_SHOTGUN_COUNT 64

static gentity_t *oldTarg[MAX_SHOTGUN_COUNT], *oldAttacker;
int countTarg;

/*
===============
CalcMuzzlePointOrigin
===============
*/
void CalcMuzzlePointOrigin( const gentity_t *ent, vec3_t origin, const vec3_t forward, const vec3_t right, const vec3_t up, vec3_t muzzlePoint ) {
	VectorCopy( ent->client->ps.origin, origin );
	origin[2] += ent->client->ps.viewheight;
	VectorMA( origin, 14.0f, forward, muzzlePoint );
	// snap to integer coordinates for more efficient network bandwidth usage
	//SnapVector( muzzlePoint );
}

/*
================
G_BounceProjectile
================
*/
static void G_BounceProjectile( vec3_t start, vec3_t impact, vec3_t dir, vec3_t endout ) {
	vec3_t v, newv;
	float dot;

	VectorSubtract( impact, start, v );
	dot = DotProduct( v, dir );
	VectorMA( v, -2 * dot, dir, newv );

	VectorNormalizeFast( newv );
	VectorMA( impact, 8192, newv, endout );
}

/*
======================================================================

GAUNTLET

======================================================================
*/

/*
===============
Weapon_Gauntlet
===============
*/
static void Weapon_Gauntlet( gentity_t *ent ) {
}

/*
===============
CheckGauntletAttack
===============
*/
qboolean CheckGauntletAttack( gentity_t *ent ) {
	trace_t tr;
	vec3_t end;
	gentity_t *tent;
	gentity_t *traceEnt;
	int damage;

	// set aiming directions
	AngleVectors( ent->client->ps.viewangles, s_forward, s_right, s_up );

	CalcMuzzlePointOrigin( ent, muzzle_origin, s_forward, s_right, s_up, muzzle );

	VectorMA( muzzle_origin, ( 32.0f + 14.0f ), s_forward, end );

	trap_Trace( &tr, muzzle_origin, NULL, NULL, end, ent->s.number, MASK_SHOT );
	if ( tr.surfaceFlags & SURF_NOIMPACT ) {
		return qfalse;
	}

	if ( ent->client->noclip ) {
		return qfalse;
	}

	traceEnt = &g_entities[tr.entityNum];

	// send blood impact
	if ( traceEnt->takedamage && traceEnt->client ) {
		tent = G_TempEntity( tr.endpos, EV_MISSILE_HIT );
		tent->s.otherEntityNum = traceEnt->s.number;
		tent->s.eventParm = DirToByte( tr.plane.normal );
		tent->s.weapon = ent->s.weapon;
	}

	if ( !traceEnt->takedamage ) {
		return qfalse;
	}

	if ( ent->client->ps.powerups[PW_QUAD] ) {
		G_AddEvent( ent, EV_POWERUP_QUAD, 0 );
		s_quadFactor = g_quadfactor.value;
	} else {
		s_quadFactor = 1.0f;
	}
	if ( ent->client->persistantPowerup && ent->client->persistantPowerup->item && ent->client->persistantPowerup->item->giTag == PW_DOUBLER ) {
		s_quadFactor *= 2;
	}

	if ( g_instantgib.integer )
		damage = 500; //High damage in instant gib (normally enough to gib)
	else
		damage = g_gauntletDamage.integer * ( g_chaos.integer ? 2 : 1 ) * s_quadFactor;
	G_Damage( traceEnt, ent, ent, s_forward, tr.endpos,
	          damage, 0, MOD_GAUNTLET );

	return qtrue;
}

/*
======================================================================

MACHINEGUN

======================================================================
*/

//unlagged - attack prediction #3
// moved from g_weapon.c
/*
======================
SnapVectorTowards

Round a vector to integers for more efficient network
transmission, but make sure that it rounds towards a given point
rather than blindly truncating. This prevents it from truncating 
into a wall.
======================
*/
void SnapVectorTowards( vec3_t v, vec3_t to ) {
	int i;

	for ( i = 0; i < 3; i++ ) {
		if ( to[i] <= v[i] ) {
			v[i] = (int)v[i];
		} else {
			v[i] = (int)v[i] + 1;
		}
	}
}
//unlagged - attack prediction #3

#define CHAINGUN_SPREAD 600.0f
#define MACHINEGUN_SPREAD 200
#define MACHINEGUN_DAMAGE ( g_machinegunDamage.integer )
#define MACHINEGUN_TEAM_DAMAGE ( g_machinegunTeamDamage.integer )

/*
======================
Bullet_Fire
======================
*/
static void Bullet_Fire( gentity_t *ent, float spread, int damage ) {
	trace_t tr;
	vec3_t end;
	vec3_t impactpoint, bouncedir;
	float r;
	float u;
	gentity_t *tent;
	gentity_t *traceEnt;
	int i, passent;

	//unlagged - attack prediction #2
	// we have to use something now that the client knows in advance
	int seed = ent->client->attackTime % 256;
	//unlagged - attack prediction #2

	damage *= s_quadFactor;

	r = Q_random( &seed ) * M_PI * 2.0f;
	u = sin( r ) * Q_crandom( &seed ) * spread * 16;
	r = cos( r ) * Q_crandom( &seed ) * spread * 16;
	//unlagged - attack prediction #2

	VectorMA( muzzle_origin, ( 8192.0f * 16.0f ), s_forward, end );
	VectorMA( end, r, s_right, end );
	VectorMA( end, u, s_up, end );

	passent = ent->s.number;
	for ( i = 0; i < 10; i++ ) {

		//unlagged - backward reconciliation #2
		// backward-reconcile the other clients
		G_DoTimeShiftFor( ent );
		//unlagged - backward reconciliation #2

		trap_Trace( &tr, muzzle_origin, NULL, NULL, end, passent, MASK_SHOT );

		//unlagged - backward reconciliation #2
		// put them back
		G_UndoTimeShiftFor( ent );
		//unlagged - backward reconciliation #2

		if ( tr.surfaceFlags & SURF_NOIMPACT ) {
			return;
		}

		traceEnt = &g_entities[tr.entityNum];

		// snap the endpos to integers, but nudged towards the line
		SnapVectorTowards( tr.endpos, muzzle_origin );

		// send bullet impact
		if ( traceEnt->takedamage && traceEnt->client ) {
			tent = G_TempEntity( tr.endpos, EV_BULLET_HIT_FLESH );
			tent->s.eventParm = traceEnt->s.number;
			//unlagged - attack prediction #2
			// we need the client number to determine whether or not to
			// suppress this event
			tent->s.clientNum = ent->s.clientNum;
			//unlagged - attack prediction #2
			if ( LogAccuracyHit( traceEnt, ent ) ) {
				ent->client->accuracy_hits++;
			}
		} else {
			tent = G_TempEntity( tr.endpos, EV_BULLET_HIT_WALL );
			tent->s.eventParm = DirToByte( tr.plane.normal );
			//unlagged - attack prediction #2
			// we need the client number to determine whether or not to
			// suppress this event
			tent->s.clientNum = ent->s.clientNum;
			//unlagged - attack prediction #2
		}
		tent->s.otherEntityNum = ent->s.number;

		if ( traceEnt->takedamage ) {
			if ( traceEnt->client && traceEnt->client->invulnerabilityTime > level.time ) {
				if ( G_InvulnerabilityEffect( traceEnt, s_forward, tr.endpos, impactpoint, bouncedir ) ) {
					G_BounceProjectile( muzzle, impactpoint, bouncedir, end );
					VectorCopy( impactpoint, muzzle );
					// the player can hit him/herself with the bounced rail
					passent = ENTITYNUM_NONE;
				} else {
					VectorCopy( tr.endpos, muzzle );
					passent = traceEnt->s.number;
				}
				continue;
			} else {
				if ( spread == CHAINGUN_SPREAD ) {
					G_Damage( traceEnt, ent, ent, s_forward, tr.endpos,
					          damage, 0, MOD_CHAINGUN );
					ent->client->accuracy[WP_CHAINGUN][1]++;
				} else {
					G_Damage( traceEnt, ent, ent, s_forward, tr.endpos,
					          damage, 0, MOD_MACHINEGUN );
					ent->client->accuracy[WP_MACHINEGUN][1]++;
				}
			}
		}
		break;
	}
}

/*
======================================================================

BFG

======================================================================
*/

/*
======================
BFG_Fire
======================
*/
static void BFG_Fire( gentity_t *ent ) {
	gentity_t *m;

	m = fire_bfg( ent, muzzle, s_forward );
	m->damage *= s_quadFactor;
	m->splashDamage *= s_quadFactor;

	//	VectorAdd( m->s.pos.trDelta, ent->client->ps.velocity, m->s.pos.trDelta );	// "real" physics
}

/*
======================================================================

SHOTGUN

======================================================================
*/

// DEFAULT_SHOTGUN_SPREAD and DEFAULT_SHOTGUN_COUNT	are in bg_public.h, because
// client predicts same spreads
#define DEFAULT_SHOTGUN_DAMAGE 10

/*
======================
ShotgunPellet
======================
*/
static qboolean ShotgunPellet( const vec3_t start, const vec3_t end, gentity_t *ent ) {
	trace_t tr;
	int damage, i, passent;
	gentity_t *traceEnt;
	vec3_t impactpoint, bouncedir;
	vec3_t tr_start, tr_end;
	qboolean hitPlayer = qfalse;

	passent = ent->s.number;
	oldAttacker = ent;
	VectorCopy( start, tr_start );
	VectorCopy( end, tr_end );
	for ( i = 0; i < 10; i++ ) {
		trap_Trace( &tr, tr_start, NULL, NULL, tr_end, passent, MASK_SHOT );
		traceEnt = &g_entities[tr.entityNum];

		// send bullet impact
		if ( tr.surfaceFlags & SURF_NOIMPACT ) {
			return qfalse;
		}

		if ( traceEnt->takedamage ) {
			if ( ( countTarg == 0 || oldTarg[countTarg - 1] != traceEnt ) && countTarg < MAX_SHOTGUN_COUNT ) {
				oldTarg[countTarg] = traceEnt;
				oldTarg[countTarg]->sumShotgunDamage = 0;
				countTarg++;
			}
			damage = DEFAULT_SHOTGUN_DAMAGE * s_quadFactor;
			if ( traceEnt->client && traceEnt->client->invulnerabilityTime > level.time ) {
				if ( G_InvulnerabilityEffect( traceEnt, s_forward, tr.endpos, impactpoint, bouncedir ) ) {
					G_BounceProjectile( tr_start, impactpoint, bouncedir, tr_end );
					VectorCopy( impactpoint, tr_start );
					// the player can hit him/herself with the bounced rail
					passent = ENTITYNUM_NONE;
				} else {
					VectorCopy( tr.endpos, tr_start );
					passent = traceEnt->s.number;
				}
				continue;
			} else {
				if ( LogAccuracyHit( traceEnt, ent ) ) {
					hitPlayer = qtrue;
				}
				G_Damage( traceEnt, ent, ent, s_forward, tr.endpos,
				          damage, 0, MOD_SHOTGUN );
				return hitPlayer;
			}
		}
		return qfalse;
	}
	return qfalse;
}

// this should match CG_ShotgunPattern
/*
======================
ShotgunPattern
======================
*/
static void ShotgunPattern( const vec3_t origin, const vec3_t origin2, int seed, gentity_t *ent ) {
	int i, count;
	float r, u;
	vec3_t end;
	vec3_t forward, right, up;
	qboolean hitClient = qfalse;

	//unlagged - attack prediction #2
	// use this for testing
	//Com_Printf( "Server seed: %d\n", seed );
	//unlagged - attack prediction #2

	// derive the right and up vectors from the forward vector, because
	// the client won't have any other information
	VectorCopy( origin2, forward );
	VectorNormalizeFast( forward );
	PerpendicularVector( right, forward );
	CrossProduct( forward, right, up );

	countTarg = 0;

	//unlagged - backward reconciliation #2
	// backward-reconcile the other clients
	G_DoTimeShiftFor( ent );
	//unlagged - backward reconciliation #2

	// generate the "random" spread pattern
	count = g_chaos.integer ? DEFAULT_SHOTGUN_COUNT * 3 : DEFAULT_SHOTGUN_COUNT;
	for ( i = 0; i < count; i++ ) {
		r = Q_crandom( &seed ) * DEFAULT_SHOTGUN_SPREAD * 16;
		u = Q_crandom( &seed ) * DEFAULT_SHOTGUN_SPREAD * 16;
		VectorMA( origin, ( 8192.0f * 16.0f ), forward, end );
		VectorMA( end, r, right, end );
		VectorMA( end, u, up, end );
		if ( ShotgunPellet( origin, end, ent ) && !hitClient ) {
			hitClient = qtrue;
			ent->client->accuracy_hits++;
		}
	}
	for ( i = 0; i < countTarg; i++ ) {
		if ( oldTarg[i]->sumShotgunDamage && oldTarg[i] != oldAttacker && g_damagePlums.integer ) {
			DamagePlum( oldAttacker, oldTarg[i]->r.currentOrigin, oldTarg[i]->sumShotgunDamage );
		}
	}
	if ( hitClient )
		ent->client->accuracy[WP_SHOTGUN][1]++;

	//unlagged - backward reconciliation #2
	// put them back
	G_UndoTimeShiftFor( ent );
	//unlagged - backward reconciliation #2
}

/*
======================
weapon_supershotgun_fire
======================
*/
static void weapon_supershotgun_fire( gentity_t *ent ) {
	gentity_t *tent;

	// send shotgun blast
	tent = G_TempEntity( muzzle, EV_SHOTGUN );
	VectorScale( s_forward, 4096.0f, tent->s.origin2 );

	SnapVector( tent->s.origin2 );
	//Sago: This sound like a bad idea...
	//unlagged - attack prediction #2
	tent->s.eventParm = ent->client->attackTime % 256; // seed for spread pattern
	//unlagged - attack prediction #2
	tent->s.otherEntityNum = ent->s.number;

	ShotgunPattern( muzzle_origin, tent->s.origin2, tent->s.eventParm, ent );

	if ( g_chaos.integer ) {
		VectorMA( ent->client->ps.velocity, -g_knockback.value * 0.25f, s_forward, ent->client->ps.velocity );
		if ( !ent->client->ps.pm_time ) {
			ent->client->ps.pm_flags |= PMF_TIME_KNOCKBACK;
			ent->client->ps.pm_time = 100;
		}
	}
}

/*
======================================================================

GRENADE LAUNCHER

======================================================================
*/

/*
======================
weapon_grenadelauncher_fire
======================
*/
static void weapon_grenadelauncher_fire( gentity_t *ent ) {
	gentity_t *m;

	// extra vertical velocity
	s_forward[2] += 0.2f;
	VectorNormalizeFast( s_forward );

	m = fire_grenade( ent, muzzle, s_forward );
	m->damage *= s_quadFactor;
	m->splashDamage *= s_quadFactor;

	//	VectorAdd( m->s.pos.trDelta, ent->client->ps.velocity, m->s.pos.trDelta );	// "real" physics
}

/*
======================================================================

ROCKET

======================================================================
*/

/*
======================
Weapon_RocketLauncher_SpreadFire
======================
*/
static void Weapon_RocketLauncher_SpreadFire( gentity_t *ent ) {
	gentity_t *m;
	gclient_t *client;
	vec3_t newforward;
	vec3_t angles;

	client = ent->client;

	// First shot, slightly to the right
	AngleVectors( client->ps.viewangles, s_forward, s_right, NULL );
	VectorMA( s_forward, 0.1f, s_right, newforward );
	VectorNormalize( newforward );
	vectoangles( newforward, angles );

	AngleVectors( angles, s_forward, s_right, s_up );
	CalcMuzzlePoint( ent, s_forward, s_right, s_up, muzzle );

	m = fire_rocket( ent, muzzle, s_forward );
	m->damage *= s_quadFactor;
	m->splashDamage *= s_quadFactor;

	// Second shot, slightly to the left
	AngleVectors( client->ps.viewangles, s_forward, s_right, NULL );
	VectorMA( s_forward, -0.1f, s_right, newforward );
	VectorNormalize( newforward );
	vectoangles( newforward, angles );

	AngleVectors( angles, s_forward, s_right, s_up );
	CalcMuzzlePoint( ent, s_forward, s_right, s_up, muzzle );

	m = fire_rocket( ent, muzzle, s_forward );
	m->damage *= s_quadFactor;
	m->splashDamage *= s_quadFactor;
}

/*
======================
Weapon_RocketLauncher_Fire
======================
*/
static void Weapon_RocketLauncher_Fire( gentity_t *ent ) {
	gentity_t *m;

	m = fire_rocket( ent, muzzle, s_forward );
	m->damage *= s_quadFactor;
	m->splashDamage *= s_quadFactor;

	if ( g_chaos.integer ) {
		Weapon_RocketLauncher_SpreadFire( ent );
	}

	//	VectorAdd( m->s.pos.trDelta, ent->client->ps.velocity, m->s.pos.trDelta );	// "real" physics
}

/*
======================================================================

PLASMA GUN

======================================================================
*/

/*
======================
Weapon_Plasmagun_Fire
======================
*/
static void Weapon_Plasmagun_Fire( gentity_t *ent ) {
	gentity_t *m;

	m = fire_plasma( ent, muzzle, s_forward );
	m->damage *= s_quadFactor;
	m->splashDamage *= s_quadFactor;

	//	VectorAdd( m->s.pos.trDelta, ent->client->ps.velocity, m->s.pos.trDelta );	// "real" physics
}

/*
======================================================================

RAILGUN

======================================================================
*/

/*
=================
weapon_railgun_fire
=================
*/
#define MAX_RAIL_HITS 4
static void weapon_railgun_fire( gentity_t *ent ) {
	vec3_t end;
	vec3_t impactpoint, bouncedir;
	vec3_t tracefrom;
	trace_t trace;
	gentity_t *tent;
	gentity_t *traceEnt;
	int damage;
	int i;
	int hits;
	int kills;
	int unlinked;
	int passent;
	gentity_t *unlinkedEntities[MAX_RAIL_HITS];

	damage = g_railgunDamage.integer * s_quadFactor;
	if ( g_instantgib.integer )
		damage = 800;

	VectorMA( muzzle_origin, RAILGUN_RANGE, s_forward, end );
	VectorCopy( muzzle_origin, tracefrom );

	//unlagged - backward reconciliation #2
	// backward-reconcile the other clients
	G_DoTimeShiftFor( ent );
	//unlagged - backward reconciliation #2

	// trace only against the solids, so the railgun will go through people
	unlinked = 0;
	hits = 0;
	kills = 0;
	passent = ent->s.number;
	do {
		if ( g_railThroughWalls.integer ) {
			trap_Trace( &trace, tracefrom, NULL, NULL, end, ent->s.number, MASK_SHOT );
		} else {
			trap_Trace( &trace, muzzle_origin, NULL, NULL, end, passent, MASK_SHOT );
		}
		if ( trace.entityNum >= ENTITYNUM_MAX_NORMAL ) {
			if ( g_railThroughWalls.integer ) {
				if ( trace.surfaceFlags & SURF_SKY || trace.fraction == 1.0f ) {
					break;
				} else {
					VectorMA( trace.endpos, 1, s_forward, tracefrom );
					continue;
				}
			} else if ( g_railJump.integer ) {
				G_RailJump( trace.endpos, ent );
				break;
			} else {
				break;
			}
		}
		traceEnt = &g_entities[trace.entityNum];
		if ( traceEnt->takedamage ) {
			if ( traceEnt->client && traceEnt->client->invulnerabilityTime > level.time ) {
				if ( G_InvulnerabilityEffect( traceEnt, s_forward, trace.endpos, impactpoint, bouncedir ) ) {
					G_BounceProjectile( muzzle, impactpoint, bouncedir, end );
					// snap the endpos to integers to save net bandwidth, but nudged towards the line
					SnapVectorTowards( trace.endpos, muzzle );
					// send railgun beam effect
					tent = G_TempEntity( trace.endpos, EV_RAILTRAIL );
					// set player number for custom colors on the railtrail
					tent->s.clientNum = ent->s.clientNum;
					VectorCopy( muzzle, tent->s.origin2 );
					// move origin a bit to come closer to the drawn gun muzzle
					VectorMA( tent->s.origin2, 4, s_right, tent->s.origin2 );
					VectorMA( tent->s.origin2, -1, s_up, tent->s.origin2 );
					tent->s.eventParm = 255; // don't make the explosion at the end
					//
					VectorCopy( impactpoint, muzzle );
					// the player can hit him/herself with the bounced rail
					passent = ENTITYNUM_NONE;
				}
			} else {
				if ( LogAccuracyHit( traceEnt, ent ) ) {
					hits++;
				}
				G_Damage( traceEnt, ent, ent, s_forward, trace.endpos, damage, 0, MOD_RAILGUN );
				if ( traceEnt->health <= 0 ) {
					kills++;
				}
			}
		}
		if ( trace.contents & CONTENTS_SOLID ) {
			if ( g_railJump.integer ) {
				G_RailJump( trace.endpos, ent );
			}
			break; // we hit something solid enough to stop the beam
		}
		// unlink this entity, so the next trace will go past it
		trap_UnlinkEntity( traceEnt );
		unlinkedEntities[unlinked] = traceEnt;
		unlinked++;
	} while ( unlinked < MAX_RAIL_HITS );

	//unlagged - backward reconciliation #2
	// put them back
	G_UndoTimeShiftFor( ent );
	//unlagged - backward reconciliation #2

	// link back in any entities we unlinked
	for ( i = 0; i < unlinked; i++ ) {
		trap_LinkEntity( unlinkedEntities[i] );
	}

	// the final trace endpos will be the terminal point of the rail trail

	if ( !g_chaos.integer ) {
		// snap the endpos to integers to save net bandwidth, but nudged towards the line
		SnapVectorTowards( trace.endpos, muzzle_origin );

		// send railgun beam effect
		tent = G_TempEntity( trace.endpos, EV_RAILTRAIL );

		// set player number for custom colors on the railtrail
		tent->s.clientNum = ent->s.clientNum;

		VectorCopy( muzzle, tent->s.origin2 );
		// move origin a bit to come closer to the drawn gun muzzle
		VectorMA( tent->s.origin2, 4, s_right, tent->s.origin2 );
		VectorMA( tent->s.origin2, -1, s_up, tent->s.origin2 );

		SnapVector( tent->s.origin2 );

		// no explosion at end if SURF_NOIMPACT, but still make the trail
		if ( trace.surfaceFlags & SURF_NOIMPACT ) {
			tent->s.eventParm = 255; // don't make the explosion at the end
		} else {
			tent->s.eventParm = DirToByte( trace.plane.normal );
		}
		tent->s.clientNum = ent->s.clientNum;
		if ( g_railThroughWalls.integer ) {
			tent->r.svFlags |= SVF_BROADCAST;
		}
	} else if ( trace.entityNum != ENTITYNUM_NONE && !( trace.surfaceFlags & SURF_NOIMPACT ) ) {
		tent = G_TempEntity( trace.endpos, EV_MISSILE_MISS );
		tent->s.eventParm = DirToByte( trace.plane.normal );
		tent->s.weapon = WP_LIGHTNING;
	}

	// give the shooter a reward sound if they have made two railgun hits in a row
	if ( hits == 0 ) {
		// complete miss
		ent->client->accurateCount = 0;
		ent->client->railgunRapidFire = 0;
	} else {
		// check for "impressive" reward sound
		ent->client->accurateCount += hits;
		if ( ent->client->accurateCount >= 2 ) {
			ent->client->accurateCount -= 2;
			ent->client->ps.persistant[PERS_IMPRESSIVE_COUNT]++;
			G_LogPrintf( "Award: %i %i: %s gained the %s award!\n", ent->client->ps.clientNum, 2, ent->client->pers.netname, "IMPRESSIVE" );
			if ( !level.hadBots ) //There has not been any bots
				ChallengeMessage( ent, AWARD_IMPRESSIVE );
			// add the sprite over the player's head
			G_SendAward( ent, MEDAL_IMPRESSIVE );
			if ( g_railgunImpressiveFastReload.integer ) {
				ent->client->railgunRapidFire = 1;
			}
		}
		ent->client->accuracy_hits++;
		ent->client->accuracy[WP_RAILGUN][1]++;
	}

	if ( kills >= 2 ) {
		G_Printf( "%s ^7got a %i-kill ^1COLLATERAL ^7with one rail!\n", ent->client->pers.netname, kills );
		trap_SendServerCommand( ent->client->ps.clientNum, "collateral" );
	}

	if ( ent->client->railgunRapidFire && ent->client->ps.weaponTime > RAIL_RELOAD_FAST ) {
		ent->client->ps.weaponTime = RAIL_RELOAD_FAST;
	}
}

/*
======================================================================

GRAPPLING HOOK

======================================================================
*/

/*
======================
Weapon_GrapplingHook_Fire
======================
*/
void Weapon_GrapplingHook_Fire( gentity_t *ent ) {
	AngleVectors( ent->client->ps.viewangles, s_forward, s_right, s_up );
	CalcMuzzlePoint( ent, s_forward, s_right, s_up, muzzle );

	if ( !ent->client->fireHeld && !ent->client->hook )
		fire_grapple( ent, muzzle, s_forward );

	ent->client->fireHeld = qtrue;
}

/*
======================
Weapon_HookFree
======================
*/
void Weapon_HookFree( gentity_t *ent ) {
	ent->parent->client->hook = NULL;
	ent->parent->client->ps.pm_flags &= ~PMF_GRAPPLE_PULL;
	G_FreeEntity( ent );
}

/*
======================
Weapon_HookThink
======================
*/
void Weapon_HookThink( gentity_t *ent ) {
	if ( ent->enemy ) {
		vec3_t v, oldorigin;

		VectorCopy( ent->r.currentOrigin, oldorigin );
		v[0] = ent->enemy->r.currentOrigin[0] + ( ent->enemy->r.mins[0] + ent->enemy->r.maxs[0] ) * 0.5f;
		v[1] = ent->enemy->r.currentOrigin[1] + ( ent->enemy->r.mins[1] + ent->enemy->r.maxs[1] ) * 0.5f;
		v[2] = ent->enemy->r.currentOrigin[2] + ( ent->enemy->r.mins[2] + ent->enemy->r.maxs[2] ) * 0.5f;
		SnapVectorTowards( v, oldorigin ); // save net bandwidth

		G_SetOrigin( ent, v );
	}

	VectorCopy( ent->r.currentOrigin, ent->parent->client->ps.grapplePoint );
}

/*
======================================================================

LIGHTNING GUN

======================================================================
*/

/*
======================
Weapon_LightningGrab
======================
*/
void Weapon_LightningGrab( gentity_t *ent ) {
	trace_t tr;
	vec3_t end;
	gentity_t *target = ent->client->grabbedTarget;

	if ( !g_chaos.integer || ent->client->ps.pm_type != PM_NORMAL || ent->client->ps.weapon != WP_LIGHTNING ||
	     !target->inuse || target->client->ps.pm_type != PM_NORMAL ||
	     DistanceSquared( ent->r.currentOrigin, target->r.currentOrigin ) > Square( LIGHTNING_RANGE ) ) {
		ent->client->grabbedTarget = NULL;
		return;
	}

	// set aiming directions
	AngleVectors( ent->client->ps.viewangles, s_forward, s_right, s_up );

	if ( ent->client->pers.cmd.buttons & BUTTON_ATTACK ) {
		CalcMuzzlePoint( ent, s_forward, s_right, s_up, muzzle );
		VectorMA( muzzle, LIGHTNING_RANGE / 4, s_forward, end );
		trap_Trace( &tr, muzzle, target->r.mins, target->r.maxs, end, ent->s.number, CONTENTS_SOLID | CONTENTS_PLAYERCLIP );
		VectorSubtract( tr.endpos, target->r.currentOrigin, end );
		VectorScale( end, 10, target->client->ps.velocity );
	} else {
		VectorScale( s_forward, g_knockback.value, target->client->ps.velocity );
		target->client->ps.pm_flags |= PMF_TIME_KNOCKBACK;
		target->client->ps.pm_time = FRAMETIME;
		ent->client->grabbedTarget = NULL;
	}

	target->client->ps.groundEntityNum = ENTITYNUM_NONE;
	target->client->lastSentFlying = ent->s.number;
	target->client->lastSentFlyingTime = level.time;
}

/*
======================
Weapon_LightningFire
======================
*/
static void Weapon_LightningFire( gentity_t *ent ) {
	trace_t tr;
	vec3_t end;
	vec3_t impactpoint, bouncedir;
	gentity_t *traceEnt, *tent;
	int damage, i, passent;

	if ( ent->client->grabbedTarget ) {
		return;
	}

	damage = g_lightningDamage.integer * s_quadFactor;

	passent = ent->s.number;
	for ( i = 0; i < 10; i++ ) {
		VectorMA( muzzle_origin, LIGHTNING_RANGE, s_forward, end );

		//Sago: I'm not sure this should receive backward reconciliation. It is not a real instant hit weapon, it can normally be dogded
		//unlagged - backward reconciliation #2
		// backward-reconcile the other clients
		G_DoTimeShiftFor( ent );
		//unlagged - backward reconciliation #2

		trap_Trace( &tr, muzzle_origin, NULL, NULL, end, passent, MASK_SHOT );

		//unlagged - backward reconciliation #2
		// put them back
		G_UndoTimeShiftFor( ent );
		//unlagged - backward reconciliation #2

		// if not the first trace (the lightning bounced of an invulnerability sphere)
		if ( i ) {
			// add bounced off lightning bolt temp entity
			// the first lightning bolt is a cgame only visual
			//
			tent = G_TempEntity( muzzle, EV_LIGHTNINGBOLT );
			VectorCopy( tr.endpos, end );
			SnapVector( end );
			VectorCopy( end, tent->s.origin2 );
		}
		if ( tr.entityNum == ENTITYNUM_NONE ) {
			return;
		}

		traceEnt = &g_entities[tr.entityNum];

		if ( traceEnt->takedamage ) {
			if ( traceEnt->client && traceEnt->client->invulnerabilityTime > level.time ) {
				if ( G_InvulnerabilityEffect( traceEnt, s_forward, tr.endpos, impactpoint, bouncedir ) ) {
					G_BounceProjectile( muzzle, impactpoint, bouncedir, end );
					VectorCopy( impactpoint, muzzle );
					VectorSubtract( end, impactpoint, s_forward );
					VectorNormalizeFast( s_forward );
					// the player can hit him/herself with the bounced lightning
					passent = ENTITYNUM_NONE;
				} else {
					VectorCopy( tr.endpos, muzzle );
					passent = traceEnt->s.number;
				}
				continue;
			} else {
				if ( g_chaos.integer && traceEnt->client && traceEnt->health > 0 && ( !OnSameTeam( ent, traceEnt ) || g_friendlyFire.integer ) ) {
					ent->client->grabbedTarget = traceEnt;
					return;
				}
				if ( LogAccuracyHit( traceEnt, ent ) ) {
					ent->client->accuracy_hits++;
					ent->client->accuracy[WP_LIGHTNING][1]++;
				}
				G_Damage( traceEnt, ent, ent, s_forward, tr.endpos,
				          damage, 0, MOD_LIGHTNING );
			}
		}

		if ( traceEnt->takedamage && traceEnt->client ) {
			tent = G_TempEntity( tr.endpos, EV_MISSILE_HIT );
			tent->s.otherEntityNum = traceEnt->s.number;
			tent->s.eventParm = DirToByte( tr.plane.normal );
			tent->s.weapon = ent->s.weapon;
		} else if ( !( tr.surfaceFlags & SURF_NOIMPACT ) ) {
			tent = G_TempEntity( tr.endpos, EV_MISSILE_MISS );
			tent->s.eventParm = DirToByte( tr.plane.normal );
			tent->s.weapon = ent->s.weapon;
		}

		break;
	}
}

/*
======================================================================

NAILGUN

======================================================================
*/

/*
======================
Weapon_Nailgun_Fire
======================
*/
static void Weapon_Nailgun_Fire( gentity_t *ent ) {
	gentity_t *m;
	int count;

	for ( count = 0; count < NUM_NAILSHOTS; count++ ) {
		m = fire_nail( ent, muzzle, s_forward, s_right, s_up );
		m->damage *= s_quadFactor;
		m->splashDamage *= s_quadFactor;
	}

	//	VectorAdd( m->s.pos.trDelta, ent->client->ps.velocity, m->s.pos.trDelta );	// "real" physics
}

/*
======================================================================

PROXIMITY MINE LAUNCHER

======================================================================
*/

/*
======================
weapon_proxlauncher_fire
======================
*/
static void weapon_proxlauncher_fire( gentity_t *ent ) {
	gentity_t *m;

	// extra vertical velocity
	s_forward[2] += 0.2f;
	VectorNormalizeFast( s_forward );

	m = fire_prox( ent, muzzle, s_forward );
	m->damage *= s_quadFactor;
	m->splashDamage *= s_quadFactor;

	//	VectorAdd( m->s.pos.trDelta, ent->client->ps.velocity, m->s.pos.trDelta );	// "real" physics
}

//======================================================================

/*
===============
LogAccuracyHit
===============
*/
qboolean LogAccuracyHit( gentity_t *target, gentity_t *attacker ) {
	if ( !target->takedamage ) {
		return qfalse;
	}

	if ( target == attacker ) {
		return qfalse;
	}

	if ( !target->client ) {
		return qfalse;
	}

	if ( !attacker->client ) {
		return qfalse;
	}

	if ( target->client->ps.stats[STAT_HEALTH] <= 0 ) {
		return qfalse;
	}

	if ( OnSameTeam( target, attacker ) ) {
		return qfalse;
	}

	return qtrue;
}

/*
===============
CalcMuzzlePoint

set muzzle location relative to pivoting eye
===============
*/
void CalcMuzzlePoint( gentity_t *ent, vec3_t forward, vec3_t right, vec3_t up, vec3_t muzzlePoint ) {
	VectorCopy( ent->s.pos.trBase, muzzlePoint );
	muzzlePoint[2] += ent->client->ps.viewheight;
	VectorMA( muzzlePoint, 14, forward, muzzlePoint );
	// snap to integer coordinates for more efficient network bandwidth usage
	SnapVector( muzzlePoint );
}

/*
===============
FireWeapon
===============
*/
void FireWeapon( gentity_t *ent ) {
	//Make people drop out of follow mode (this should be moved, so people can change between players.)
	if ( ent->client->sess.spectatorState == SPECTATOR_FOLLOW ) {
		StopFollowing( ent );
		return;
	}

	if ( ent->client->ps.powerups[PW_QUAD] ) {
		s_quadFactor = g_quadfactor.value;
	} else {
		s_quadFactor = 1.0f;
	}
	if ( ent->client->persistantPowerup && ent->client->persistantPowerup->item && ent->client->persistantPowerup->item->giTag == PW_DOUBLER ) {
		s_quadFactor *= 2;
	}

	if ( ent->client->spawnprotected )
		ent->client->spawnprotected = qfalse;

	// track shots taken for accuracy tracking. Grapple is not a weapon and gauntet is just not tracked
	if ( ent->s.weapon != WP_GRAPPLING_HOOK && ent->s.weapon != WP_GAUNTLET ) {
		if ( ent->s.weapon == WP_NAILGUN ) {
			ent->client->accuracy_shots += NUM_NAILSHOTS;
			ent->client->accuracy[WP_NAILGUN][0]++;
		} else {
			ent->client->accuracy_shots++;
			ent->client->accuracy[ent->s.weapon][0]++;
		}
	}

	// set aiming directions
	AngleVectors( ent->client->ps.viewangles, s_forward, s_right, s_up );

	CalcMuzzlePointOrigin( ent, muzzle_origin, s_forward, s_right, s_up, muzzle );

	// fire the specific weapon
	switch ( ent->s.weapon ) {
		case WP_GAUNTLET:
			Weapon_Gauntlet( ent );
			break;
		case WP_LIGHTNING:
			Weapon_LightningFire( ent );
			break;
		case WP_SHOTGUN:
			weapon_supershotgun_fire( ent );
			break;
		case WP_MACHINEGUN:
			if ( g_gametype.integer != GT_TEAM ) {
				Bullet_Fire( ent, MACHINEGUN_SPREAD, MACHINEGUN_DAMAGE );
			} else {
				Bullet_Fire( ent, MACHINEGUN_SPREAD, MACHINEGUN_TEAM_DAMAGE );
			}
			break;
		case WP_GRENADE_LAUNCHER:
			weapon_grenadelauncher_fire( ent );
			break;
		case WP_ROCKET_LAUNCHER:
			Weapon_RocketLauncher_Fire( ent );
			break;
		case WP_PLASMAGUN:
			Weapon_Plasmagun_Fire( ent );
			break;
		case WP_RAILGUN:
			weapon_railgun_fire( ent );
			break;
		case WP_BFG:
			BFG_Fire( ent );
			break;
		case WP_GRAPPLING_HOOK:
			Weapon_GrapplingHook_Fire( ent );
			break;
		case WP_NAILGUN:
			Weapon_Nailgun_Fire( ent );
			break;
		case WP_PROX_LAUNCHER:
			weapon_proxlauncher_fire( ent );
			break;
		case WP_CHAINGUN:
			Bullet_Fire( ent, CHAINGUN_SPREAD, MACHINEGUN_DAMAGE );
			break;
		default:
			// FIXME		G_Error( "Bad ent->s.weapon" );
			break;
	}
}

/*
===============
KamikazeRadiusDamage
===============
*/
static void KamikazeRadiusDamage( vec3_t origin, gentity_t *attacker, float damage, float radius ) {
	gentity_t *ent;
	int entityList[MAX_GENTITIES];
	int numListedEntities;
	vec3_t mins, maxs;
	vec3_t v;
	vec3_t dir;
	int i, e;

	if ( radius < 1 ) {
		radius = 1;
	}

	for ( i = 0; i < 3; i++ ) {
		mins[i] = origin[i] - radius;
		maxs[i] = origin[i] + radius;
	}

	numListedEntities = trap_EntitiesInBox( mins, maxs, entityList, MAX_GENTITIES );

	for ( e = 0; e < numListedEntities; e++ ) {
		ent = &g_entities[entityList[e]];

		if ( !ent->takedamage ) {
			continue;
		}

		// dont hit things we have already hit
		if ( ent->kamikazeTime > level.time ) {
			continue;
		}

		// find the distance from the edge of the bounding box
		for ( i = 0; i < 3; i++ ) {
			if ( origin[i] < ent->r.absmin[i] ) {
				v[i] = ent->r.absmin[i] - origin[i];
			} else if ( origin[i] > ent->r.absmax[i] ) {
				v[i] = origin[i] - ent->r.absmax[i];
			} else {
				v[i] = 0;
			}
		}

		if ( VectorLengthSquared( v ) >= Square( radius ) ) {
			continue;
		}

		VectorSubtract( ent->r.currentOrigin, origin, dir );
		// push the center of mass higher than the origin so players
		// get knocked into the air more
		dir[2] += 24;
		G_Damage( ent, NULL, attacker, dir, origin, damage, DAMAGE_RADIUS | DAMAGE_NO_TEAM_PROTECTION, MOD_KAMIKAZE );
		ent->kamikazeTime = level.time + 3000;
	}
}

/*
===============
KamikazeShockWave
===============
*/
static void KamikazeShockWave( vec3_t origin, gentity_t *attacker, float damage, float push, float radius ) {
	gentity_t *ent;
	int entityList[MAX_GENTITIES];
	int numListedEntities;
	vec3_t mins, maxs;
	vec3_t v;
	vec3_t dir;
	int i, e;

	if ( radius < 1 )
		radius = 1;

	for ( i = 0; i < 3; i++ ) {
		mins[i] = origin[i] - radius;
		maxs[i] = origin[i] + radius;
	}

	numListedEntities = trap_EntitiesInBox( mins, maxs, entityList, MAX_GENTITIES );

	for ( e = 0; e < numListedEntities; e++ ) {
		ent = &g_entities[entityList[e]];

		// dont hit things we have already hit
		if ( ent->kamikazeShockTime > level.time ) {
			continue;
		}

		// find the distance from the edge of the bounding box
		for ( i = 0; i < 3; i++ ) {
			if ( origin[i] < ent->r.absmin[i] ) {
				v[i] = ent->r.absmin[i] - origin[i];
			} else if ( origin[i] > ent->r.absmax[i] ) {
				v[i] = origin[i] - ent->r.absmax[i];
			} else {
				v[i] = 0;
			}
		}

		if ( VectorLengthSquared( v ) >= Square( radius ) ) {
			continue;
		}

		VectorSubtract( ent->r.currentOrigin, origin, dir );
		dir[2] += 24;
		G_Damage( ent, NULL, attacker, dir, origin, damage, DAMAGE_RADIUS | DAMAGE_NO_TEAM_PROTECTION, MOD_KAMIKAZE );
		//
		dir[2] = 0;
		if ( VectorLengthSquared( dir ) < Square( 0.1f ) ) {
			VectorSet( dir, 1, 0, 0 );
		} else {
			VectorNormalizeFast( dir );
		}
		if ( ent->client ) {
			ent->client->ps.velocity[0] = dir[0] * push;
			ent->client->ps.velocity[1] = dir[1] * push;
			ent->client->ps.velocity[2] = 100;
		}
		ent->kamikazeShockTime = level.time + 3000;
	}
}

/*
===============
KamikazeDamage
===============
*/
static void KamikazeDamage( gentity_t *self ) {
	int i;
	float t;
	gentity_t *ent;
	vec3_t newangles;

	self->count += 100;

	if ( self->count >= KAMI_SHOCKWAVE_STARTTIME ) {
		// shockwave push back
		t = self->count - KAMI_SHOCKWAVE_STARTTIME;
		KamikazeShockWave( self->s.pos.trBase, self->activator, 25, 400, (int)(float)t * KAMI_SHOCKWAVE_MAXRADIUS / ( KAMI_SHOCKWAVE_ENDTIME - KAMI_SHOCKWAVE_STARTTIME ) );
	}
	//
	if ( self->count >= KAMI_EXPLODE_STARTTIME ) {
		// do our damage
		t = self->count - KAMI_EXPLODE_STARTTIME;
		KamikazeRadiusDamage( self->s.pos.trBase, self->activator, 400, (int)(float)t * KAMI_BOOMSPHERE_MAXRADIUS / ( KAMI_IMPLODE_STARTTIME - KAMI_EXPLODE_STARTTIME ) );
	}

	// either cycle or kill self
	if ( self->count >= KAMI_SHOCKWAVE_ENDTIME ) {
		G_FreeEntity( self );
		return;
	}
	self->nextthink = level.time + 100;

	// add earth quake effect
	newangles[0] = crandom() * 2;
	newangles[1] = crandom() * 2;
	newangles[2] = 0;
	for ( i = 0; i < MAX_CLIENTS; i++ ) {
		ent = &g_entities[i];
		if ( !ent->inuse )
			continue;
		if ( !ent->client )
			continue;

		if ( ent->client->ps.groundEntityNum != ENTITYNUM_NONE ) {
			ent->client->ps.velocity[0] += crandom() * 120;
			ent->client->ps.velocity[1] += crandom() * 120;
			ent->client->ps.velocity[2] = 30 + random() * 25;
		}

		ent->client->ps.delta_angles[0] += ANGLE2SHORT( newangles[0] - self->movedir[0] );
		ent->client->ps.delta_angles[1] += ANGLE2SHORT( newangles[1] - self->movedir[1] );
		ent->client->ps.delta_angles[2] += ANGLE2SHORT( newangles[2] - self->movedir[2] );
	}
	VectorCopy( newangles, self->movedir );
}

/*
===============
G_StartKamikaze
===============
*/
void G_StartKamikaze( gentity_t *ent ) {
	gentity_t *explosion;
	gentity_t *te;
	vec3_t snapped;

	// start up the explosion logic
	explosion = G_Spawn();

	explosion->s.eType = ET_EVENTS + EV_KAMIKAZE;
	explosion->eventTime = level.time;

	if ( ent->client ) {
		VectorCopy( ent->s.pos.trBase, snapped );
	} else if ( ent->activator ) {
		VectorCopy( ent->activator->s.pos.trBase, snapped );
	} else {
		VectorCopy( ent->r.currentOrigin, snapped );
	}
	SnapVector( snapped ); // save network bandwidth
	G_SetOrigin( explosion, snapped );

	explosion->classname = "kamikaze";
	explosion->s.pos.trType = TR_STATIONARY;

	explosion->kamikazeTime = level.time;

	explosion->think = KamikazeDamage;
	explosion->nextthink = level.time + 100;
	explosion->count = 0;
	VectorClear( explosion->movedir );

	trap_LinkEntity( explosion );

	if ( ent->client ) {
		//
		explosion->activator = ent;
		//
		ent->s.eFlags &= ~EF_KAMIKAZE;
		// nuke the guy that used it
		G_Damage( ent, ent, ent, NULL, NULL, 100000, DAMAGE_NO_PROTECTION, MOD_KAMIKAZE );
	} else if ( ent->activator ) {
		if ( !strcmp( ent->activator->classname, "bodyque" ) ) {
			explosion->activator = &g_entities[ent->activator->r.ownerNum];
		} else {
			explosion->activator = ent->activator;
		}
	} else {
		explosion->activator = ent->parent;
	}

	// play global sound at all clients
	te = G_TempEntity( snapped, EV_GLOBAL_TEAM_SOUND );
	te->r.svFlags |= SVF_BROADCAST;
	te->s.eventParm = GTS_KAMIKAZE;
}

/*
===============
Laser_Gen
===============
*/
void Laser_Gen( gentity_t *ent, int type ) {
	gentity_t *las;
	int oldtype;

	//Get rid of you?
	if ( ent->client->lasersight ) {
		oldtype = ent->client->lasersight->s.eventParm;
		G_FreeEntity( ent->client->lasersight );
		ent->client->lasersight = NULL;
		if ( oldtype == type )
			return;
	}

	las = G_Spawn();

	las->nextthink = level.time + 10;
	las->think = Laser_Think;
	las->r.ownerNum = ent->s.number;
	las->parent = ent;
	las->s.eType = ET_LASER;
	las->s.pos.trType = TR_INTERPOLATE;

	//Lets tell it if flashlight or laser
	if ( type == 2 ) {
		las->s.eventParm = 2; //tells CG that it is a flashlight
		las->classname = "flashlight";
	} else {
		las->s.eventParm = 1; //tells CG that it is a laser sight
		las->classname = "lasersight";
	}

	ent->client->lasersight = las;
}

/*
===============
Laser_Think
===============
*/
void Laser_Think( gentity_t *self ) {
	vec3_t end, start, forward, right, up;
	trace_t tr;

	//If Player Dies, You Die -> now thanks to Camouflage!
	if ( self->parent->client->ps.pm_type != PM_NORMAL || self->parent->client->lasersight != self ) {
		G_FreeEntity( self );
		return;
	}

	//Set Aiming Directions
	AngleVectors( self->parent->client->ps.viewangles, forward, right, up );
	VectorCopy( self->parent->client->ps.origin, start );
	start[2] += self->parent->client->ps.viewheight;
	VectorMA( start, 8192, forward, end );

	//Trace Position
	trap_Trace( &tr, start, NULL, NULL, end, self->parent->s.number, MASK_SHOT );

	//Did you not hit anything?
	if ( tr.surfaceFlags & SURF_NOIMPACT || tr.surfaceFlags & SURF_SKY ) {
		self->nextthink = level.time + 10;
		trap_UnlinkEntity( self );
		return;
	}

	//Move you forward to keep you visible
	if ( tr.fraction != 1 ) VectorMA( tr.endpos, -4, forward, tr.endpos );

	//Set Your position
	VectorCopy( tr.endpos, self->r.currentOrigin );
	VectorCopy( tr.endpos, self->s.pos.trBase );

	vectoangles( tr.plane.normal, self->s.angles );

	trap_LinkEntity( self );

	//Prep next move
	self->nextthink = level.time + 10;
}
