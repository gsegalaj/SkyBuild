#include "aetherium/ServerBridge.h"
#include "building/BuildingManager.h"
#include "building/PlaceableRegistry.h"
#include "ui/imgui/UI.h"

#include <mutex>
#include <nlohmann/json.hpp>
#include <unordered_map>

namespace SkyBuild::ServerBridge {
namespace {
constexpr auto CHANGE_EVENT = "SkyBuild_Change";
constexpr auto ADOPT_EVENT = "Aetherium_Adopt";
constexpr auto FORGET_EVENT = "Aetherium_Forget";
constexpr auto OWNED_EVENT = "Aetherium_Owned";

// The furniture the player has, as the server last said; nothing until it says
std::mutex haveMutex;
bool hasAll = false;
std::unordered_map<RE::FormID, int> owned;

void Own(const nlohmann::json &have) {
  {
    std::scoped_lock lock(haveMutex);
    hasAll = have.value("all", false);
    owned.clear();
    for (const auto &[id, count] : have.at("own").items())
      owned[static_cast<RE::FormID>(std::stoul(id))] = count.get<int>();
  }
  UI::LoadPlaceableCarousel(); // the menu shows the new counts
}

// Set while the server's own pieces are taken in or dropped: those are not reported back
bool quiet = false;
struct Quiet {
  Quiet() { quiet = true; }
  ~Quiet() { quiet = false; }
};

void Send(const nlohmann::json &change) {
  const auto text = change.dump();
  SKSE::ModCallbackEvent event{CHANGE_EVENT, RE::BSFixedString(text.c_str()), 0.0F, nullptr};
  SKSE::GetModCallbackEventSource()->SendEvent(&event);
}

// { "ref", "building" (the server's number for it, made here if new), "origin": [x, y, z], "yaw",
//   "grid": [x, y, z], "type" }
// shortcut: a side piece later set where a plain one goes forgets which way it faced; SkyBuild then reads it as
// facing x. Send sideY along too if that shows in play
void Adopt(const nlohmann::json &piece) {
  auto *ref = RE::TESForm::LookupByID<RE::TESObjectREFR>(piece.at("ref").get<RE::FormID>());
  auto *base = ref ? ref->GetBaseObject() : nullptr;
  const auto *definition = base ? PlaceableRegistry::FindUnique(base) : nullptr;
  const auto building = piece.at("building").get<BuildingManager::BuildingID>();
  if (!definition || building == BuildingManager::INVALID_BUILDING_ID)
    return;
  const auto &o = piece.at("origin");
  const auto &g = piece.at("grid");
  Quiet hush;
  BuildingManager::AdoptBuilding({building, {o[0].get<float>(), o[1].get<float>(), o[2].get<float>()},
                                  piece.at("yaw").get<float>()});
  const auto type = static_cast<BuildingManager::GridObjectType>(piece.at("type").get<int>());
  BuildingManager::AddPlacedObject(ref, building, {g[0].get<int>(), g[1].get<int>(), g[2].get<int>()}, type,
                                   definition->grid, definition->identity);
}

void Forget(const nlohmann::json &piece) {
  Quiet hush;
  BuildingManager::RemovePlacedObject(piece.at("ref").get<RE::FormID>());
}

class Listener : public RE::BSTEventSink<SKSE::ModCallbackEvent> {
public:
  RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent *a_event,
                                        RE::BSTEventSource<SKSE::ModCallbackEvent> *) override {
    if (!a_event)
      return RE::BSEventNotifyControl::kContinue;
    const std::string name = a_event->eventName.c_str();
    if (name != ADOPT_EVENT && name != FORGET_EVENT && name != OWNED_EVENT)
      return RE::BSEventNotifyControl::kContinue;
    const std::string text = a_event->strArg.c_str();
    // On the game's own thread, where SkyBuild changes its pieces
    SKSE::GetTaskInterface()->AddTask([name, text] {
      try {
        const auto piece = nlohmann::json::parse(text);
        if (name == ADOPT_EVENT)
          Adopt(piece);
        else if (name == OWNED_EVENT)
          Own(piece);
        else
          Forget(piece);
      } catch (const std::exception &e) {
        spdlog::warn("Aetherium: {} not understood: {}", name, e.what());
      }
    });
    return RE::BSEventNotifyControl::kContinue;
  }
};
} // namespace

int Have(RE::FormID a_base) {
  auto *object = RE::TESForm::LookupByID<RE::TESBoundObject>(a_base);
  const auto *definition = object ? PlaceableRegistry::FindUnique(object) : nullptr;
  if (!definition || !definition->requiredMaterials.empty())
    return -1;
  std::scoped_lock lock(haveMutex);
  if (hasAll)
    return -1;
  const auto found = owned.find(a_base);
  return found == owned.end() ? 0 : found->second;
}

void Initialize() {
  static Listener listener;
  SKSE::GetModCallbackEventSource()->AddEventSink(&listener);
}

// A piece placed or moved: { "put": ref, "base", "pos": [x, y, z], "rot": [x, y, z] (radians), "scale",
// "building", "origin": [x, y, z], "yaw", "grid": [x, y, z], "type", "sideY" }
void Placed(RE::TESObjectREFR *a_object) {
  if (quiet || !a_object)
    return;
  const auto &placed = BuildingManager::GetPlacedObjects();
  const auto found = placed.find(a_object->GetFormID());
  const auto *base = a_object->GetBaseObject();
  if (found == placed.end() || !base)
    return;
  const auto building = BuildingManager::GetBuilding(found->second.buildingID);
  if (!building)
    return;
  const auto pos = a_object->GetPosition();
  const auto rot = a_object->GetAngle();
  const auto &grid = found->second.gridPosition;
  Send({{"put", a_object->GetFormID()},
        {"base", base->GetFormID()},
        {"pos", {pos.x, pos.y, pos.z}},
        {"rot", {rot.x, rot.y, rot.z}},
        {"scale", a_object->GetScale()},
        {"building", building->id},
        {"origin", {building->origin.x, building->origin.y, building->origin.z}},
        {"yaw", building->yaw},
        {"grid", {grid.x, grid.y, grid.z}},
        {"type", static_cast<int>(found->second.type)},
        {"sideY", found->second.sideY}});
}

// A piece removed: { "gone": ref }
void Removed(RE::FormID a_formID) {
  if (!quiet)
    Send({{"gone", a_formID}});
}
} // namespace SkyBuild::ServerBridge
