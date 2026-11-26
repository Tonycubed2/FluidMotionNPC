#pragma once

// v42: Creature Motion (Nexus 200397) compatibility.
// Creature Motion moves some creatures by hand in combat: flying (Chaurus Hunter, Ice Wraith, wisps, Netch, Seeker,
// atronachs, Dragon Priest, Vampire Lord), burrowing (Mudcrab, Chaurus, Ash Spawn, Ash Hopper), wall crawling
// (Chaurus, Mudcrab, Ash Hopper, Frostbite and Dwarven Spider) and leaping (Ash Hopper). It sets their position every
// frame and keeps their physics in the "on ground" state while they fly or crawl, so FluidMotionNPC would otherwise
// jump/route/climb the same creature in the same frames. When CreatureMotion.dll is loaded, every race that Creature
// Motion has a move switched on for (per CreatureMotion.ini, re-read on each save load like Creature Motion does) is
// left to Creature Motion. Without Creature Motion this does nothing.
namespace CreatureMotionCompat
{
	void Reload();
	bool Owns(RE::Actor* a_actor);
}
