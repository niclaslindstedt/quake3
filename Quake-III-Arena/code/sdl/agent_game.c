/*
** agent_game.c -- agent tooling inside the game module (not id code; a debug aid).
**
** Compiled into the qagame QVM (Makefile.sdl: GAME_SRC) against the game's own
** g_local.h, so it can read the entities the unmodified game holds.  A QVM has no
** exported symbols and no file I/O outside the game folder, so the engine's
** agent_ents (sdl/agent_sv.c) runs the server console command "agent_game_ents"
** (dispatched by game/g_svcmds.c:ConsoleCommand) with the console redirected, and
** this file prints the entities as JSON lines.  Floats are printed as their bits
** ("@f<int>") and times in ms ("@t<int>"), so the engine writes them exactly
** (%.9g) without the QVM's sprintf, which has no %g.
** Read-only: nothing here changes the game's state.
**
** This program is free software; you can redistribute it and/or modify it
** under the terms of the GNU General Public License version 2 or later.
*/

#include "../game/g_local.h"

static char	agent_line[2048];

static void Agent_Flush( void ) {
	trap_Printf( agent_line );
	agent_line[0] = 0;
}

static void Agent_Add( const char *s ) {
	if ( strlen( agent_line ) + strlen( s ) >= sizeof( agent_line ) - 1 ) {
		Agent_Flush();
	}
	Q_strcat( agent_line, sizeof( agent_line ), s );
}

static void Agent_String( const char *key, const char *s ) {
	char	esc[8];

	Agent_Add( va( "\"%s\": \"", key ) );
	if ( s ) {
		for ( ; *s; s++ ) {
			int c = *(unsigned char *)s;
			if ( c == '"' || c == '\\' ) {
				esc[0] = '\\';
				esc[1] = c;
				esc[2] = 0;
			} else if ( c < 0x20 || c == '@' || c >= 0x7f ) {
				static const char hex[] = "0123456789abcdef";	// no %x in the QVM's sprintf
				esc[0] = '\\';
				esc[1] = 'u';
				esc[2] = '0';
				esc[3] = '0';
				esc[4] = hex[( c >> 4 ) & 15];
				esc[5] = hex[c & 15];
				esc[6] = 0;
			} else {
				esc[0] = c;
				esc[1] = 0;
			}
			Agent_Add( esc );
		}
	}
	Agent_Add( "\", " );
}

static void Agent_Float( float v ) {
	union { float f; int i; } u;

	u.f = v;
	Agent_Add( va( "@f%i", u.i ) );
}

static void Agent_Vec( const char *key, const vec3_t v ) {
	Agent_Add( va( "\"%s\": [", key ) );
	Agent_Float( v[0] );
	Agent_Add( ", " );
	Agent_Float( v[1] );
	Agent_Add( ", " );
	Agent_Float( v[2] );
	Agent_Add( "], " );
}

static int Agent_EntNum( const gentity_t *e ) {
	return e ? (int)( e - g_entities ) : -1;
}

/*
Prints, with the console redirected by the engine:
  agent_game_ents <level.time> <level.startTime>
  one line per in-use entity (classname starting with the prefix, when not empty): a JSON object
  agent_game_end <count>
*/
void Agent_Game_Ents( const char *prefix ) {
	int		i, n = 0, plen = strlen( prefix );

	agent_line[0] = 0;
	Agent_Add( va( "agent_game_ents %i %i\n", level.time, level.startTime ) );
	Agent_Flush();

	for ( i = 0; i < level.num_entities; i++ ) {
		gentity_t	*e = &g_entities[i];
		gclient_t	*cl = e->client;
		int			ground;

		if ( !e->inuse ) {
			continue;
		}
		if ( plen && ( !e->classname || Q_strncmp( e->classname, (char *)prefix, plen ) ) ) {
			continue;
		}
		ground = cl ? cl->ps.groundEntityNum : e->s.groundEntityNum;

		Agent_Add( va( "{\"num\": %i, ", i ) );
		Agent_String( "classname", e->classname );
		Agent_String( "targetname", e->targetname );
		Agent_String( "target", e->target );
		Agent_String( "model", e->model );
		Agent_String( "model2", e->model2 );
		Agent_String( "netname", cl ? cl->pers.netname : "" );
		Agent_Vec( "origin", e->r.currentOrigin );
		Agent_Vec( "angles", cl ? cl->ps.viewangles : e->r.currentAngles );
		Agent_Vec( "mins", e->r.mins );
		Agent_Vec( "maxs", e->r.maxs );
		Agent_Vec( "velocity", cl ? cl->ps.velocity : e->s.pos.trDelta );
		Agent_Add( va( "\"health\": %i, \"takedamage\": %i, \"eType\": %i, \"trType\": %i, ",
					   e->health, e->takedamage ? 1 : 0, e->s.eType, e->s.pos.trType ) );
		Agent_Add( va( "\"contents\": %i, \"flags\": %i, \"onground\": %s, \"groundentity\": %i, ",
					   e->r.contents, e->flags, ground != ENTITYNUM_NONE ? "true" : "false",
					   ground != ENTITYNUM_NONE ? ground : -1 ) );
		Agent_Add( va( "\"waterlevel\": %i, \"frame\": %i, \"nextthink\": @t%i, ", e->waterlevel, e->s.frame,
					   e->nextthink ? e->nextthink - level.startTime : 0 ) );
		Agent_Add( va( "\"enemy\": %i, \"spawnflags\": %i, \"bot\": %s, ", Agent_EntNum( e->enemy ),
					   e->spawnflags, ( e->r.svFlags & SVF_BOT ) ? "true" : "false" ) );
		if ( cl ) {
			Agent_Add( va( "\"pm_type\": %i, \"weapon\": %i, \"team\": %i, \"score\": %i}\n", cl->ps.pm_type,
						   cl->ps.weapon, cl->sess.sessionTeam, cl->ps.persistant[PERS_SCORE] ) );
		} else {
			Agent_Add( va( "\"pm_type\": -1, \"weapon\": %i, \"team\": -1, \"score\": 0}\n", e->s.weapon ) );
		}
		Agent_Flush();
		n++;
	}
	Agent_Add( va( "agent_game_end %i\n", n ) );
	Agent_Flush();
}
