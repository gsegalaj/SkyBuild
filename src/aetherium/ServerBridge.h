#pragma once
// For the Aetherium server (a SkyMP server): pieces live on the server, not in one game. What the player
// places, moves and removes goes out as the SKSE mod event "SkyBuild_Change", which the server's in-game
// scripts pass on. They answer with "Aetherium_Adopt", the server's copy of a piece for SkyBuild to snap
// onto and edit like its own, and "Aetherium_Forget", a piece to drop without reporting it.
namespace SkyBuild::ServerBridge {
void Initialize();
void Placed(RE::TESObjectREFR *a_object);
void Removed(RE::FormID a_formID);
} // namespace SkyBuild::ServerBridge
