/*
** vm_none.c -- the SDL port has no QVM compiler (JIT).
**
** NOT part of id's Quake III Arena.  id's compilers are 32-bit x86
** (qcommon/vm_x86.c) and PowerPC (vm_ppc*.c).  On x86_64 and arm64,
** qcommon/vm.c:VM_Create runs every QVM in the bytecode interpreter
** (qcommon/vm_interpreted.c) instead, so these are never called.
**
** This program is free software; you can redistribute it and/or modify it
** under the terms of the GNU General Public License version 2 or later.
*/

#include "../qcommon/vm_local.h"

void VM_Compile( vm_t *vm, vmHeader_t *header ) {
	Com_Error( ERR_FATAL, "VM_Compile: no QVM compiler on this platform" );
}

int VM_CallCompiled( vm_t *vm, int *args ) {
	Com_Error( ERR_FATAL, "VM_CallCompiled: no QVM compiler on this platform" );
	return 0;
}
