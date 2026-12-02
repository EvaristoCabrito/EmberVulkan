#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "assets/AssetManager.h"
#include "render/SpriteFormat.h"
#include "rhi/Image.h"
#include "rhi/UploadQueue.h"

namespace ember {

class Bindless;
class VulkanContext;

using SpriteClipId = uint32_t;
inline constexpr SpriteClipId kNoSpriteClip = UINT32_MAX;
inline constexpr uint32_t kNoTexture = UINT32_MAX;

// Character sprite residency. Every clip's small "tail" version stays on the GPU from start to end;
// full-quality clips stream in when asked for and leave, least recently used first, when the GPU
// budget needs room. Nothing ever waits: a clip draws from its tail until its full version lands.
// Pinned clips (pin(): a fight's characters) are loaded whole before the fight opens and held to its end instead.
//
// Each frame the game says which clips it draws now (and which it will soon) with request(); the
// higher the priority, the sooner it streams. A clip requested this frame is never evicted.
// Main thread only.
class SpriteSystem {
 public:
  struct Budget {
    uint64_t gpuBytes = 1ull << 30;  // full-quality clips (tails are separate and always resident)
  };

  // Priorities for request(): what is on screen beats what is coming.
  static constexpr int32_t kOnScreen = 100;
  static constexpr int32_t kSoon = 50;
  static constexpr int32_t kPinned = 200;

  SpriteSystem(VulkanContext& context, Bindless& bindless, AssetManager& assets, UploadQueue& uploads, const Budget& budget);
  ~SpriteSystem();
  SpriteSystem(const SpriteSystem&) = delete;
  SpriteSystem& operator=(const SpriteSystem&) = delete;

  // Reads the roster (sprites/roster) of the mounted archives and starts loading every tail (once; later calls do nothing).
  void start();
  // A new fight (a map opening; the game's one system lives from the title to the end, SharedSprites.h): the last fight's
  // pins let go, but nothing of theirs leaves the GPU until this fight's pins are known (at the next update()), so a clip
  // pinned again (the party, from map to map) is not loaded again. Alta / Leve and the full-clip pool are decided there
  // again, for this fight's pins; the pool is kept when it still fits them.
  void beginFight();
  // True once every clip's header and tail are on the GPU.
  bool ready() const { return rosterRead_ && tailsPending_ == 0 && headersPending_ == 0; }
  // How far start() has got: headers and tails on the GPU, out of two per clip (0 / 0 until the roster is read).
  std::pair<uint32_t, uint32_t> startupProgress() const {
    const uint32_t total = rosterRead_ ? static_cast<uint32_t>(clips_.size()) * 2u : 0u;
    const uint32_t pending = std::min(total, headersPending_ + tailsPending_);
    return {total - pending, total};
  }

  SpriteClipId find(std::string_view set, std::string_view clip) const;
  // A clip's normal-map twin ("<clip>~n" in the same set, cut beside it from the art's normal map; video_sprite.py `normalMap`), or
  // kNoSpriteClip. Known once find() has named the clip (the cooked header holds no set name).
  SpriteClipId normalOf(SpriteClipId id) const { return id < normals_.size() ? normals_[id] : kNoSpriteClip; }
  size_t clipCount() const { return clips_.size(); }
  const SpriteClipHeader& header(SpriteClipId id) const { return clips_[id]->header; }

  void request(SpriteClipId id, int32_t priority);

  // A clip held from now on (a fight's characters: every pose they can play), loaded before the fight opens, never
  // evicted, never drawn from its tail once it has landed. Pins made before the clip headers are read get GPU memory of
  // their own on top of the budget (later ones, e.g. a summon, share it). A clip with `twoVersions` (the cast in
  // content/sprite-quality.json) is held at full resolution (Alta) or as its "base" (Leve: every mip from kBaseFirstMip,
  // the same frames at half resolution, a quarter of the memory, in an image of its own).
  void pin(std::string_view set, std::string_view clip, bool twoVersions = false);
  // Personagens Leve (true) or Alta, asked before the headers are read; Alta that does not fit the GPU becomes Leve.
  void setLight(bool light) { lightAsked_ = light; }
  bool lightActive() const { return lightActive_; }
  // Pinned clips on the GPU, out of all pinned (one that cannot be made counts as done: logged).
  std::pair<uint32_t, uint32_t> pinProgress() const;
  bool isPinned(SpriteClipId id) const { return id < clips_.size() && clips_[id]->pinned && (!fullShared_ || clips_[id]->light); }
  static constexpr uint32_t kBaseFirstMip = 1;

  struct Texture {
    uint32_t index = kNoTexture;  // bindless texture-array index; kNoTexture = not drawable yet
    bool full = false;            // false: drawing from the tail
  };
  Texture texture(SpriteClipId id) const;

  // Once per frame, before rendering.
  void update();
  // The renderer must wait for this upload-timeline value before sampling (already signalled when
  // a texture is published, so the wait is free).
  uint64_t uploadWaitValue() const { return uploadWaitValue_; }

  struct Stats {
    uint32_t clips = 0, resident = 0, loading = 0, uploading = 0;
    uint64_t residentBytes = 0;  // full clips on the GPU or on their way (counted against the budget)
    uint64_t budgetBytes = 0;
    uint64_t tailBytes = 0;
    uint64_t evictions = 0;      // since start
    uint64_t starvedRequests = 0;  // requests that found no room in the budget (since start)
    uint64_t poolBytes = 0;        // GPU memory reserved for full clips (budget + one block of slack)
    uint64_t poolRetries = 0;      // image creations that found the pool too fragmented (since start)
    uint64_t baseBytes = 0;        // pinned clips' bases on the GPU (outside the budget)
  };
  Stats stats() const;

 private:
  enum class State : uint8_t { Idle, Loading, Uploading, Resident };

  struct Clip {
    AssetId clipAsset = 0;
    AssetHandle headerHandle;
    bool headerReady = false;
    SpriteClipHeader header{};

    AssetHandle tailHandle;
    Image tailImage;
    ImageUpload tailUpload;
    uint32_t tailIndex = kNoTexture;

    State state = State::Idle;
    AssetHandle fullHandle;
    Image fullImage;
    ImageUpload fullUpload;
    uint32_t fullIndex = kNoTexture;
    VkDeviceSize memoryBytes = 0, memoryAlignment = 1;  // the full image's real GPU footprint
    VkDeviceSize baseMemoryBytes = 0;                   // the half-resolution base image's real GPU footprint
    uint64_t baseAllocBytes = 0;                        // the allocated base image's VMA size in VRAM

    uint64_t lastRequested = 0;  // frame
    int32_t priority = 0;        // highest asked for this frame
    bool requestedThisFrame = false;

    // Pinned clips: held whole (full resolution) or, Leve, as a base (mips from kBaseFirstMip, cut from the full asset).
    bool pinned = false;
    bool kept = false;         // pinned by the last fight: let go at this fight's decision unless pinned again
    bool twoVersions = false;  // in the cast list: Alta / Leve
    bool light = false;        // held as its base (decided when the pool is made; a summon's when it is pinned)
    State baseState = State::Idle;
    bool baseFailed = false;  // could not be made: the clip draws its tail until its full version lands
    AssetHandle baseHandle;
    Image baseImage;
    ImageUpload baseUpload;
    uint32_t baseIndex = kNoTexture;
    bool needsBase() const { return header.tailFirstMip > kBaseFirstMip; }  // else the tail is already as sharp
  };

  struct Retired {
    Image image;
    uint32_t index;
    uint64_t frame;  // destroyed once the GPU is surely past this frame
  };

  ImageDesc clipImageDesc(const SpriteClipHeader& header, uint32_t firstMip) const;
  void measureClips();
  void decideFight();
  void destroyFullPool();
  void dropBase(Clip& clip);
  void evict(Clip& clip);
  void retire(Image& image, uint32_t& index);
  void updateStartup();
  bool makeRoom(uint64_t bytes);
  void makeHole(const Clip& want);
  bool startUpload(Clip& clip);
  void addPin(SpriteClipId id, std::string set, bool twoVersions);
  void updateBases();

  VulkanContext& context_;
  Bindless& bindless_;
  AssetManager& assets_;
  UploadQueue& uploads_;
  Budget budget_;

  bool started_ = false;
  bool rosterRead_ = false;  // the roster arrived and its clips are listed
  AssetHandle rosterHandle_;
  std::vector<std::unique_ptr<Clip>> clips_;  // stable addresses: uploads point at members
  std::unordered_map<AssetId, SpriteClipId> byAsset_;
  // find(): each clip's normal-map twin (normalOf), and whether it was looked for already
  mutable std::vector<SpriteClipId> normals_;
  mutable std::vector<bool> normalsLooked_;
  uint32_t headersPending_ = 0, tailsPending_ = 0;

  // Full clips live in one pool allocated up front: creating an image then never asks the driver
  // for memory (a fresh driver allocation cost up to 12 ms on the main thread).
  VmaPool fullPool_ = VK_NULL_HANDLE;
  VkDeviceSize fullPoolBlock_ = 0;
  uint64_t fullPoolBytes_ = 0;
  // measureClips (once, when every header is in): the largest full clip's real footprint and the memory type the pool takes.
  bool measured_ = false;
  VkDeviceSize largestClip_ = 0;
  uint32_t fullMemoryType_ = 0;
  uint64_t streamingBytes_ = 0;  // the streaming budget asked for (budget_.gpuBytes adds each fight's pinned clips to it)
  bool fightPending_ = false;    // beginFight: decided at the next update() once every header is in

  uint64_t frame_ = 0;
  uint64_t residentBytes_ = 0;
  uint64_t tailBytes_ = 0;
  uint64_t evictions_ = 0, starved_ = 0, poolRetries_ = 0;
  uint64_t uploadWaitValue_ = 0;
  std::vector<SpriteClipId> requested_;  // this frame
  struct PendingPin {
    AssetId asset;
    std::string set;
    bool twoVersions;
  };
  std::vector<PendingPin> pendingPins_;  // pinned before the roster was read
  std::vector<SpriteClipId> pinned_;
  std::vector<std::string> pinnedSet_;   // each pinned clip's sprite set (one character's poses)
  uint64_t baseBytes_ = 0;
  bool lightAsked_ = false, lightActive_ = false;
  bool fullShared_ = false;
  bool decided_ = false;  // the pool is made and each pinned clip's Alta / Leve is set: loads may start
  bool pinsLogged_ = false;
  std::chrono::steady_clock::time_point pinsAsked_{};
  std::vector<Retired> retired_;
};

}  // namespace ember
