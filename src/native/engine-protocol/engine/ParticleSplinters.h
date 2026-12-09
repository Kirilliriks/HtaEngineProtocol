// ParticleSplinters.h
//
// The level's pieces ([particle-splinter]: ParticleSplinter, a breaking object's thrown pieces or ones a level's file
// places). A level's file may place pieces under the ground (r2m1: 144 within 7 m of the point (0, 0, 0)). The game
// removes a piece more than 2 m under the ground in the piece's own update, which does not run far from the players. A
// load wakes every physics object (a saved game keeps no sleeping state), and the landscape grid ([landscape-collision])
// turns a cell's collisions on while an awake object is in it: the ground pushes the buried pieces up, the next save
// keeps them piled on the ground, and a load of that save wakes the pile at once on each other. The physics solver puts
// touching awake bodies into one group and asks the stack for its matrix (contacts x 3 rows, squared, 4 bytes): r2m1's
// pile, 1349 contacts, asks 65.5 MB, and the Community Remaster's hta.exe reserves 4 MB (the others 50 MB).
//
// Settle runs before the first physics step of a level's load (ServerHooks' patch of [hooks] server-physics-step: the
// load steps the physics right after it made the level's objects), when nothing has moved yet:
//  - a piece more than its own buried depth under the ground is removed (the rule of its update), then the deletion
//    pass runs;
//  - a piece at rest (no velocity: the saves seen write one only for a moving piece) is put asleep (Freeze), as it lay
//    when the game was saved. The game would wake it and let it fall asleep after some still steps; a pile does not
//    live through the first step. An asleep piece wakes as the game wakes one: something awake touches it.

#pragma once

namespace Engine
{
    class ParticleSplinters
    {
    public:
        ParticleSplinters() = delete;

        // Before the first physics step of a level's load. Game thread, outside the objects' update.
        static void Settle();
    };
}
