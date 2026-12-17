#pragma once
// For the Aetherium server (a SkyMP server): pieces live on the server, not in one game. What the player
// places, moves and removes goes out as the SKSE mod event "SkyBuild_Change", which the server's in-game
// scripts pass on. They answer with "Aetherium_Adopt", the server's copy of a piece for SkyBuild to snap
// onto and edit like its own, "Aetherium_Forget", a piece to drop without reporting it, and "Aetherium_Owned",
// the furniture the player has: { "all": true } or { "own": { form id: count } }.
namespace SkyBuild::ServerBridge {
void Initialize();
void Placed(RE::TESObjectREFR *a_object);
void Removed(RE::FormID a_formID);
// How many of a piece the player has, for furniture: a piece with no materials in its pack, which the server
// places from the player's furniture. -1: not furniture, or the player has everything
int Have(RE::FormID a_base);
} // namespace SkyBuild::ServerBridge
