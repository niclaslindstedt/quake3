/*
** agent_sv.c -- server half of setpos / getpos (sdl/agent.c).
**
** NOT part of id's Quake III Arena.  server.h and client.h can't be mixed in
** one file.  The game module (a QVM) owns the player, but its playerState_t is
** shared with the engine (SV_GameClientNum, set up by trap_LocateGameData), so
** the engine can move the player between two game frames.  The vanilla cheat
** "setviewpos" (game/g_cmds.c) goes through TeleportPlayer, which spawns
** teleport effects, kills what is at the destination and pushes the player
** forward at 400 ups; setpos does none of that.
**
** This program is free software; you can redistribute it and/or modify it
** under the terms of the GNU General Public License version 2 or later.
*/

#include "../server/server.h"

static int Agent_SV_LocalClient( void ) {
	int i;

	if ( !com_sv_running || !com_sv_running->integer || sv.state != SS_GAME || !svs.clients ) {
		return -1;
	}
	for ( i = 0; i < sv_maxclients->integer; i++ ) {
		if ( svs.clients[i].state == CS_ACTIVE && svs.clients[i].netchan.remoteAddress.type == NA_LOOPBACK ) {
			return i;
		}
	}
	return -1;
}

qboolean Agent_SV_SetPos( const vec3_t origin, const vec3_t angles ) {
	int				num = Agent_SV_LocalClient(), i;
	client_t		*cl;
	playerState_t	*ps;
	sharedEntity_t	*ent;

	if ( num < 0 ) {
		Com_Printf( "setpos: needs a local server with the player in the game\n" );
		return qfalse;
	}
	cl = &svs.clients[num];
	ps = SV_GameClientNum( num );
	ent = SV_GentityNum( num );

	VectorCopy( origin, ps->origin );
	VectorClear( ps->velocity );
	ps->pm_time = 0;
	ps->pm_flags &= ~( PMF_TIME_KNOCKBACK | PMF_TIME_WATERJUMP | PMF_TIME_LAND );
	ps->eFlags ^= EF_TELEPORT_BIT;	// don't interpolate from the old position
	// view angles = command angles + delta_angles (bg_pmove.c:PM_UpdateViewAngles),
	// set as in g_client.c:SetClientViewAngle
	for ( i = 0; i < 3; i++ ) {
		ps->delta_angles[i] = ANGLE2SHORT( angles[i] ) - cl->lastUsercmd.angles[i];
	}
	VectorCopy( angles, ps->viewangles );

	VectorCopy( origin, ent->s.pos.trBase );
	VectorCopy( origin, ent->r.currentOrigin );
	VectorCopy( angles, ent->s.apos.trBase );
	SV_LinkEntity( ent );
	return qtrue;
}

qboolean Agent_SV_GetPos( vec3_t origin, vec3_t angles ) {
	int				num = Agent_SV_LocalClient();
	playerState_t	*ps;

	if ( num < 0 ) {
		return qfalse;
	}
	ps = SV_GameClientNum( num );
	VectorCopy( ps->origin, origin );
	VectorCopy( ps->viewangles, angles );
	return qtrue;
}

/*
=============================================================================
Entities at a game time (agent_ents, agent_at): read-only.

The game is a QVM: it exports no symbols and writes files only inside the game folder.
So the engine runs the game console command "agent_game_ents" (sdl/agent_game.c, compiled
into qagame) with the console redirected into a buffer, and writes the JSON file here.
=============================================================================
*/

static char	*ents_text;
static int	ents_len, ents_cap;
static int	game_start_time = -1;	// svs.time when the game was initialized (level.startTime)

static void Agent_SV_EntsFlush( char *s ) {
	int n = strlen( s );

	if ( ents_len + n + 1 > ents_cap ) {
		ents_cap = ( ents_len + n + 1 ) * 2;
		ents_text = realloc( ents_text, ents_cap );
	}
	memcpy( ents_text + ents_len, s, n + 1 );
	ents_len += n;
}

// sdl/agent.c's Agent_LoadStage calls this after the game's init in SV_SpawnServer (stage
// "sv.game"), where svs.time is the game's level.startTime
void Agent_SV_GameStarted( void ) {
	game_start_time = svs.time;
}

// seconds since the map started (level.time - level.startTime), or -1 when no local game runs
double Agent_SV_LevelTime( void ) {
	if ( !com_sv_running || !com_sv_running->integer || sv.state != SS_GAME || !gvm || game_start_time < 0 ) {
		return -1;
	}
	return ( svs.time - game_start_time ) / 1000.0;
}

static void Agent_SV_WriteJSONString( FILE *f, const char *s ) {
	fputc( '"', f );
	for ( ; *s; s++ ) {
		unsigned char c = (unsigned char)*s;
		if ( c == '"' || c == '\\' ) {
			fprintf( f, "\\%c", c );
		} else if ( c < 0x20 ) {
			fprintf( f, "\\u%04x", c );
		} else {
			fputc( c, f );
		}
	}
	fputc( '"', f );
}

static void Agent_SV_WriteFloat( FILE *f, double v ) {
	if ( v != v || v > 3.5e38 || v < -3.5e38 ) {
		fprintf( f, "null" );
	} else {
		fprintf( f, "%.9g", v );
	}
}

// one entity line from the game: "@f<bits>" is a float's bits, "@t<ms>" a time in ms
static void Agent_SV_WriteEntLine( FILE *f, const char *s, const char *end ) {
	while ( s < end ) {
		if ( s[0] == '@' && ( s[1] == 'f' || s[1] == 't' ) ) {
			char	*after;
			long	v = strtol( s + 2, &after, 10 );
			if ( s[1] == 'f' ) {
				union { float f; int i; } u;
				u.i = (int)v;
				Agent_SV_WriteFloat( f, u.f );
			} else {
				Agent_SV_WriteFloat( f, v / 1000.0 );
			}
			s = after;
			continue;
		}
		fputc( *s++, f );
	}
}

/*
The fallback for a game module without agent_game_ents (a mod's own QVM, Team Arena's shipped
one): only what the engine shares with any game (sharedEntity_t: entityState_t + entityShared_t,
SV_LocateGameData; a client's playerState_t; the client slots; a brush model's "*N"). Fields that
live only in the mod's gentity_t (classname of non-clients, other models, targetname, target,
health of non-clients, takedamage, flags, waterlevel, nextthink, enemy, spawnflags) are null. "source" says
"engine" (the full dump says "game").

An entity is in use when its s.number is its own number: the game sets it when it takes the slot
(g_utils.c:G_InitGentity) and clears the whole entity when it frees it (G_FreeEntity), so a free
slot reads 0. Entity 0 is in use when client 0 is connected. Clients are classname "player", as
every game on this engine names them (g_client.c:ClientSpawn); a prefix filter can only match them.
*/
#define AGENT_STAT_HEALTH	0	// game/bg_public.h statIndex_t, the same in Team Arena
#define AGENT_PERS_SCORE	0	// game/bg_public.h persEnum_t
#define AGENT_PERS_TEAM		3

static void Agent_SV_WriteVec( FILE *f, const char *name, const vec3_t v ) {
	fprintf( f, ", \"%s\": [", name );
	Agent_SV_WriteFloat( f, v[0] );
	fputs( ", ", f );
	Agent_SV_WriteFloat( f, v[1] );
	fputs( ", ", f );
	Agent_SV_WriteFloat( f, v[2] );
	fputc( ']', f );
}

// a brush model's "*N" (trap_SetBrushModel) is the game's own model key; every other model string
// is the game's to map to an index (an item's index is even its item number), so it is null
static void Agent_SV_WriteModel( FILE *f, const char *name, const sharedEntity_t *ent ) {
	fprintf( f, ", \"%s\": ", name );
	if ( ent->r.bmodel && ent->s.modelindex > 0 ) {
		Agent_SV_WriteJSONString( f, va( "*%i", ent->s.modelindex ) );
	} else {
		fputs( "null", f );
	}
}

static int Agent_SV_WriteSharedEnts( const char *path, const char *prefix ) {
	FILE	*f;
	int		i, n = 0, plen = strlen( prefix );

	f = fopen( path, "w" );
	if ( !f ) {
		return -2;
	}
	Com_Printf( "agent_ents: the game module has no agent_game_ents (only the qagame QVM built from this source has it); writing the fields the engine shares with any game\n" );
	fprintf( f, "{\"map\": " );
	Agent_SV_WriteJSONString( f, sv_mapname->string );
	fprintf( f, ", \"skill\": %d, \"gametype\": %d, \"time\": ", Cvar_VariableIntegerValue( "g_spSkill" ),
			 Cvar_VariableIntegerValue( "g_gametype" ) );
	Agent_SV_WriteFloat( f, Agent_SV_LevelTime() );
	fprintf( f, ", \"level_time_ms\": null, \"source\": \"engine\", \"filter\": " );
	Agent_SV_WriteJSONString( f, prefix );
	fprintf( f, ", \"entities\": [" );
	for ( i = 0; i < sv.num_entities; i++ ) {
		sharedEntity_t	*ent = SV_GentityNum( i );
		client_t		*cl = NULL;
		playerState_t	*ps = NULL;
		int				ground;

		if ( i < sv_maxclients->integer && svs.clients[i].state >= CS_CONNECTED ) {
			cl = &svs.clients[i];
			if ( cl->state == CS_ACTIVE ) {
				ps = SV_GameClientNum( i );
			}
		}
		if ( ent->s.number != i || ( i == 0 && !cl ) ) {
			continue;
		}
		if ( plen && ( !cl || Q_strncmp( "player", prefix, plen ) ) ) {
			continue;	// only a client's classname is known here
		}
		fprintf( f, "%s\n {\"num\": %d, \"classname\": ", n ? "," : "", i );
		if ( cl ) {
			Agent_SV_WriteJSONString( f, "player" );
		} else {
			fputs( "null", f );
		}
		fputs( ", \"targetname\": null, \"target\": null", f );
		Agent_SV_WriteModel( f, "model", ent );
		fputs( ", \"model2\": null", f );
		fputs( ", \"netname\": ", f );
		Agent_SV_WriteJSONString( f, cl ? cl->name : "" );
		Agent_SV_WriteVec( f, "origin", ent->r.currentOrigin );
		Agent_SV_WriteVec( f, "angles", ps ? ps->viewangles : ent->r.currentAngles );
		Agent_SV_WriteVec( f, "mins", ent->r.mins );
		Agent_SV_WriteVec( f, "maxs", ent->r.maxs );
		Agent_SV_WriteVec( f, "velocity", ps ? ps->velocity : ent->s.pos.trDelta );
		if ( ps ) {
			fprintf( f, ", \"health\": %d", ps->stats[AGENT_STAT_HEALTH] );
		} else {
			fputs( ", \"health\": null", f );
		}
		ground = ps ? ps->groundEntityNum : ent->s.groundEntityNum;
		fprintf( f, ", \"takedamage\": null, \"eType\": %d, \"trType\": %d, \"contents\": %d, \"flags\": null"
				 ", \"onground\": %s, \"groundentity\": %d, \"waterlevel\": null, \"frame\": %d"
				 ", \"nextthink\": null, \"enemy\": null, \"spawnflags\": null",
				 ent->s.eType, ent->s.pos.trType, ent->r.contents, ground != ENTITYNUM_NONE ? "true" : "false",
				 ground != ENTITYNUM_NONE ? ground : -1, ent->s.frame );
		fprintf( f, ", \"bot\": %s, \"pm_type\": %d, \"weapon\": %d, \"team\": %d, \"score\": %d}",
				 cl && cl->netchan.remoteAddress.type == NA_BOT ? "true" : "false", ps ? ps->pm_type : -1,
				 ps ? ps->weapon : ent->s.weapon, ps ? ps->persistant[AGENT_PERS_TEAM] : -1,
				 ps ? ps->persistant[AGENT_PERS_SCORE] : 0 );
		n++;
	}
	fprintf( f, "\n]}\n" );
	fclose( f );
	return n;
}

// returns the number of entities written, -1 when no game runs, -2 when the file can't be written
int Agent_SV_WriteEnts( const char *path, const char *prefix ) {
	static char	rd[16384];
	char		cmd[MAX_STRING_CHARS];
	char		*line, *nl;
	FILE		*f;
	int			n = 0, level_time = 0, start_time = 0;

	if ( !com_sv_running || !com_sv_running->integer || sv.state != SS_GAME || !gvm ) {
		return -1;
	}
	ents_len = 0;
	Agent_SV_EntsFlush( "" );
	Com_sprintf( cmd, sizeof( cmd ), "agent_game_ents \"%s\"", prefix );
	Cmd_TokenizeString( cmd );
	Com_BeginRedirect( rd, sizeof( rd ), Agent_SV_EntsFlush );
	VM_Call( gvm, GAME_CONSOLE_COMMAND );
	Com_EndRedirect();

	line = strstr( ents_text, "agent_game_ents " );
	if ( !line || sscanf( line, "agent_game_ents %d %d", &level_time, &start_time ) != 2 ) {
		// a mod's own QVM (fs_game) has no agent_game_ents: dump what the engine shares with it
		return Agent_SV_WriteSharedEnts( path, prefix );
	}
	f = fopen( path, "w" );
	if ( !f ) {
		return -2;
	}
	fprintf( f, "{\"map\": " );
	Agent_SV_WriteJSONString( f, sv_mapname->string );
	fprintf( f, ", \"skill\": %d, \"gametype\": %d, \"time\": %.17g, \"level_time_ms\": %d, \"source\": \"game\", \"filter\": ",
			 Cvar_VariableIntegerValue( "g_spSkill" ), Cvar_VariableIntegerValue( "g_gametype" ),
			 ( level_time - start_time ) / 1000.0, level_time );
	Agent_SV_WriteJSONString( f, prefix );
	fprintf( f, ", \"entities\": [" );
	for ( line = strchr( line, '\n' ); line && *++line; line = nl ) {
		nl = strchr( line, '\n' );
		if ( !nl ) {
			break;
		}
		if ( *line != '{' ) {
			continue;
		}
		fprintf( f, "%s\n ", n ? "," : "" );
		Agent_SV_WriteEntLine( f, line, nl );
		n++;
	}
	fprintf( f, "\n]}\n" );
	fclose( f );
	return n;
}
