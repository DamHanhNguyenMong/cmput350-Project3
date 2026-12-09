# CMPUT 350 HW 3 — Acorn Hunt

Notes on implementation and what was implemented by which group member are in `ABOUT.txt`.

## AI Usage

AI was used to assist with documentation, including this README, ABOUT.txt and brief code comments. AI was also used to help write parts of the UI code (`UiHelpers.h` and the drawing in the pause and finish scenes). We have included the AI logs.

## Gameplay

You play a squirrel collecting acorns.

- **Acorns:** Spawners in the level drop acorns, which bounce around until the player collects them. The score in the top-left corner counts how many you have collected. Some acorns can be found floating. They aren't spawned by a spawner, but they also need to be collected to win.
- **Goal:** Reach the blue door at the end of the level.
- **Locked goal:** If you reach the door before collecting every acorn, a banner at the top of the screen shows how many are still missing.
- **Winning:** Reaching the door with every acorn opens the win screen.
- **Spikes:** Touching spikes sends the player back to their respawn point.
- **Shader:** Collecting an acorn makes the player flash purple for half a second, using the `collect` shader. The flash confirms the pickup even when the acorn is moving fast.
- **Particles:** When two acorns bump into each other, a small burst of yellow particles flies out, falls and fades.

The game starts at the main menu, and ends at the win screen, which returns to the menu.

## Controls

| Key | Action |
|---|---|
| Left / Right arrow | Run left / right |
| Z | Jump (hold for a higher jump; also wall jump) |
| C | Dash |
| Esc | Pause / resume |
| Up / Down + Enter, or mouse | Choose a button in the menu, pause and win screens |

The window is limited to 60 frames per second and key repeat is off. All speeds and timers are measured per frame.

---

## Minimum Requirements at a Glance

| Requirement | How it is met |
|---|---|
| At least three scenes | Four scenes: **menu**, **gameplay**, **pause** and **finish** (the win screen). Details in *Scenes in the game*. |
| At least two shaders on a subset of objects | **`collect`** makes the player flash purple when an acorn is picked up. **`door`** changes the goal door's look once every acorn is collected, so players can see that the goal is unlocked. Each affects only its own sprites. |
| At least three parallax layers | Sprites are drawn on separate layers, and each layer scrolls at its own speed (`WorldToWindow(point, layer)`). The sky is on layer 200 and gameplay on layer 128. Third layer is the main gameplay layer. |
| Sprites that animate | The squirrel cycles through idle and run frames (`SpriteComponent::animationFrames`). |
| 5 minutes of unique gameplay | Collect every acorn across the level (three maps), avoid spikes, use wall jumps and dashes, then reach the goal door. |

# Engine Overview

Project 3 splits the old single engine into an **engine** that owns a **stack of scenes**. Each scene is what the whole engine was in project 2: it has its own entities, systems and resources.

| Owner | Managers |
|---|---|
| `ECSEngine` (one per program) | `WindowManager`, `SoundManager`, the scene stack |
| `ECSScene` (one per scene) | `EntityManager`, `SystemManager`, `SpriteManager`, `ShaderManager`, `ParticleManager`, and a reference to the engine's `WindowManager` |

**What lives where:**
- **Sounds** are registered once in `main` and shared by every scene.
- **The window** is shared by every scene.
- **Everything else** belongs to a single scene and is destroyed with it.

**How systems reach managers.** Every system receives two pointers in `Run`:
- `EngineView*` for the engine-wide managers and the scene API.
- `SceneView*` for the managers of the scene that is running.

Systems never reach managers through globals or locals in `main`.

## Scenes in the game

```
Menu ──START──> Gameplay ──Esc──> Pause ──Resume / Esc──> back to Gameplay
                    │                └──Quit to menu────> back to Menu
                    └──goal + all acorns──> Finish ──Back to menu──> back to Menu
```

| Scene | Built by | Systems (in order) |
|---|---|---|
| Menu | `main` | `KeyboardSystem`, `MenuSystem` |
| Gameplay | `StartGameplay` (called by `MenuSystem` when START is chosen) | see *Gameplay systems* below |
| Pause | `PushPauseScene` (called by `PauseTriggerSystem`) | `KeyboardSystem`, `PauseSystem` |
| Finish | `PushFinishScene` (called by `WinTriggerSystem`) | `KeyboardSystem`, `FinishSystem` |

Each scene that reads keys has its own entity with an `InputComponent`.

## Scene semantics

**Only the top scene runs.**
- Scenes underneath are frozen. Their systems do not run and they are not drawn.
- When the top scene is removed, the scene below continues exactly where it stopped.

**Overlays show the frozen game behind them.** The pause and finish scenes still show the game underneath, but they do it without drawing the scene below:
- When the overlay is built, it copies the window into a texture (a snapshot).
- This happens mid-frame, after gameplay has drawn, so the snapshot is the last gameplay frame.
- The overlay draws that snapshot, dims it, and draws its own panel on top.

## `ECSEngine::Run()` frame loop

Each frame:

1. **`ApplyPendingChanges()`:** First applies the removals requested by `RemoveScene`, then pushes the scenes queued by `AddScene`. New scenes always go on top.
2. **Empty stack check:** If the stack is empty, the game exits.
3. **`ProcessEvents()`:** Polls SFML events. Closing the window exits.
4. **Clear:** Clears the window.
5. **Run the top scene:** Calls `DoOneFrame` on the top scene, which runs its `SystemManager`. The engine holds a local `shared_ptr` copy of the scene during this step, so the scene stays alive even if the stack changes.
6. **Finish the frame:**
   - If the scene returned `kSceneDone`, it is popped immediately and the frame is **not** displayed. This avoids showing a half-drawn frame.
   - Otherwise the engine calls `display()`. Only the engine calls `display()`.

---

# Scene API

## `EngineView<Components...>` (what systems see of the engine)

| Function | Description |
|---|---|
| `SoundManager& GetSoundManager()` | The engine's sound manager, shared by all scenes. |
| `shared_ptr<SceneView> GetScene()` | The top scene, or `nullptr` if the stack is empty. Scenes queued this frame are not on the stack yet. |
| `shared_ptr<SceneView> MakeScene()` | Creates a new empty scene. It is **not** on the stack until it is passed to `AddScene`. |
| `void AddScene(shared_ptr<SceneView>)` | **Deferred.** Queues the scene. It is pushed on top at the start of the next frame. Several calls in one frame are pushed in call order. |
| `void RemoveScene(int count = 1)` | **Deferred.** Removes `count` scenes from the top at the start of the next frame, before any queued pushes. The current frame still finishes and is displayed. |

`ECSEngine::PopScene()` removes the top scene immediately. It is used only inside the engine loop and is not part of `EngineView`.

## Two ways for a system to remove its scene

**Return `kExit` from `Run`.**
- The remaining systems of that scene are skipped for this frame.
- The scene is popped at the end of the frame, and that frame is not displayed.
- Use this for "close me", such as resuming from the pause scene or quitting from the menu.

**Call `engine->RemoveScene(n)` and return `kContinue`.**
- The scene finishes and displays the current frame.
- `n` scenes are removed next frame.
- Use this when more than one scene must go. For example, "Quit to menu" and "Back to menu" call `RemoveScene(2)` to remove the overlay and gameplay together.

**Do not combine the two in the same frame.** `kExit` already pops one scene, so the pending removals would then remove one scene too many.

`RemoveScene(2)` relies on the pause and finish scenes always sitting directly on top of gameplay.

## `SceneView<Components...>` (what systems see of their scene)

The scene gives access to its own managers:
- `GetEntityManager()`
- `GetSystemManager()`
- `GetSpriteManager()`
- `GetShaderManager()`
- `GetParticleManager()`
- `GetWindowManager()`, which returns the engine's shared window manager.

`tSceneReturn DoOneFrame(EngineView*)` runs every system once. It returns `kSceneDone` if a system returned `kExit`, and `kSceneContinue` otherwise.

`ECSScene`'s constructor is private and `ECSEngine` is a friend, so scenes can only be created through `MakeScene()`. This guarantees every scene refers to the engine's window manager.

## Lifetime / validity rules

**Scenes**
- Scenes are held by `shared_ptr`.
- A scene is alive while it is on the stack, in the queue, or held by anyone else, such as the engine's local copy during its frame.
- A scene removed in the middle of its own frame stays alive until that frame ends.

**References to a scene's managers**
- The references returned by a `SceneView` (`GetEntityManager()` and the others) are valid **only while that scene is alive**.
- Do not keep them after the scene is removed.
- Do not use them from another scene's systems.

**Per-scene IDs**
- `EntityID`s, `SpriteID`s and shader pointers belong to one scene's managers.
- An ID from the menu scene means nothing in the gameplay scene.

**Pointers passed to systems**
- The `SceneView*` passed to `System::Run` is non-owning and valid for the duration of that call.
- The `EngineView*` is valid for the lifetime of the engine.

**Destruction order**
- The engine declares `mWindowManager` before the scene vectors.
- Members are destroyed in reverse order, so every scene, and every texture or sprite inside it, is destroyed while the window still exists.

---

# Resource Managers

General rule:
- **Engine managers** are valid for the lifetime of the engine.
- **Scene managers** are valid for the lifetime of their scene.
- No manager can be copied out of its owner. They are only handed out by reference.

## SystemManager (one per scene)

Stores a `vector<unique_ptr<System<Components...>>>`.

**The `System` interface**

| Member | Description |
|---|---|
| `virtual tSystemReturn Run(EngineView*, SceneView*) = 0` | Runs one frame. Return `kContinue` to keep the scene running, or `kExit` to finish the scene. |
| `virtual const std::string& GetName() const = 0` | Name used for logging. |
| `virtual ~System()` | Virtual, so systems are destroyed correctly through the base pointer. |

**The `SystemManager` API**

| Function | Description |
|---|---|
| `void AddSystem(unique_ptr<System>&&)` | Takes ownership. Systems run in the order they were added. |
| `bool Run(EngineView*, SceneView*)` | Runs each system in order. Stops at the first `kExit`, prints that system's name, and returns `false`; the systems after it do not run this frame. Returns `true` otherwise. |
| `void ClearSystems()` | Destroys all systems. |

**Lifetime**
- Systems are owned by the `SystemManager` and destroyed with their scene, so nothing leaks.
- Systems may keep private state between frames.
- Systems may hold non-owning pointers into their own scene, because the scene outlives its systems.

## ShaderManager (one per scene)

Stores an `unordered_map<std::string, sf::Shader>`.

| Function | Description |
|---|---|
| `void RegisterShader(path, name)` | Loads the fragment shader at `path` and stores it under `name`. Throws `std::logic_error` if `name` is already registered, and `std::runtime_error` if the file cannot be loaded or compiled. |
| `sf::Shader* GetShader(name)` | Returns a pointer to the shader registered under `name`. Asserts that the name is registered. In a release build (asserts off), asking for an unregistered name is undefined behaviour, so always register before getting. |

Each scene has its own `ShaderManager`, so the same name can be registered once per scene. For example, `AddPlayer` registers `collect` every time a new gameplay scene is built, which is allowed because each new game is a new scene.

**Lifetime**
- `unordered_map` never moves its elements, so the pointer from `GetShader` stays valid for the lifetime of the scene that owns the manager.
- `SpriteComponent::shader` stores this pointer **without owning it**. It must only be used with entities in the same scene.

**Sharing**
- There is one `sf::Shader` object per name, shared by every sprite that uses it.
- A uniform set on it affects all of those sprites.

## SpriteManager (one per scene)

All sprites in a scene are packed into **one 2048 × 2048 sprite sheet** (`mTexture`), so the `SpriteSystem` can draw them with vertex arrays instead of one draw call per sprite.

**Packing**
- Regions are placed left to right in rows.
- When a region does not fit in the current row, a new row starts below the tallest region of that row.
- If the sheet is full, `RegisterTexture` throws.

| Function | Description |
|---|---|
| `SpriteID RegisterTexture(path, sourceRect)` | Copies `sourceRect` of the image at `path` into the sheet and returns a new `SpriteID`. Registering the same path and rectangle again returns the existing ID without copying again; the key is `path:x,y,w,h`. Throws if the file cannot be loaded or the sheet is full. |
| `sf::Sprite& GetSprite(SpriteID)` | The sprite for that ID. Its texture is the sheet and its texture rectangle is the packed region. Asserts the ID exists. |
| `sf::Texture& GetTexture()` | The whole sprite sheet. Pass it as the texture when drawing vertex arrays. |

**Lifetime / validity**
- `SpriteID`s are valid for the lifetime of the scene's `SpriteManager`, and only in that scene.
- The reference from `GetSprite` is valid **until the next `RegisterTexture` call**, because the vector may reallocate. Copy the sprite if you need it longer, as `SpriteSystem` does.
- The reference from `GetTexture` is valid for the lifetime of the `SpriteManager`.
- Every `sf::Sprite` points at `mTexture`, so a `SpriteManager` must never be copied or moved. Scenes are only held by pointer, so this never happens.
- Regions are never removed from the sheet. They are freed when the scene is destroyed.

## ParticleManager (one per scene)

Stores a `std::vector<Particle>`. A `Particle` has:
- `position` and `velocity`, in world pixels and pixels per second.
- `life` and `maxLife`, in seconds.
- `layer`, which defaults to 127, just in front of gameplay (128).

| Member | Description |
|---|---|
| `SpriteID textureID` | Sprite used for every particle. It must be registered in the same scene's `SpriteManager` before the first frame; `StartGameplay` registers `dot.png`. |
| `void Burst(Point2D pt, int count)` | Adds `count` particles at `pt`, each with a random direction and a speed of 60–180 pixels per second. Each lives 0.7 seconds. Called by `CollisionSystem` when two acorns collide. |
| `void Update(float dt)` | Applies gravity (400 pixels per second²), moves each particle and reduces its `life` by `dt`. Then removes dead particles by swapping each with the last one and popping, so particle order is not preserved. Called by `SpriteSystem` once per frame with `dt = 1/60`. |
| `std::vector<Particle>& GetParticles()` | The live particles. |

**Lifetime / validity**
- The reference from `GetParticles()` is valid for the lifetime of the scene.
- References or iterators to individual particles are valid only until the next `Burst` (the vector may reallocate) or `Update` (dead particles are swapped and removed).

## SoundManager (one per engine)

Stores an `unordered_map<string, sf::SoundBuffer>` for audio data and an `unordered_map<string, sf::Sound>` for playable sounds, both keyed by the registered name.

| Function | Description |
|---|---|
| `void RegisterSound(path, name)` | Loads the file into a buffer and creates a sound that plays it. Registering the same name twice throws, so all sounds are registered once in `main`, not in `StartGameplay`. |
| `sf::Sound& GetSound(name)` | The sound for that name. Call `.play()` on it. |

**Lifetime**
- A reference from `GetSound` is valid for the lifetime of the engine, because `unordered_map` never moves its elements.
- The buffers map is declared before the sounds map, so the buffers outlive the sounds that use them.
- There is one `sf::Sound` per name, so playing it again restarts it.

## WindowManager (one per engine, shared by all scenes)

Owns the `sf::RenderWindow` and the camera. The camera is stored as the world point at the window center (`mWorldCenter`) and a scale (`mWorldUnitsPerPixel`).

| Function | Description |
|---|---|
| `shared_ptr<sf::RenderWindow> GetWindow()` | The window. |
| `Rect GetWindowBounds()` | Rectangle at (0, 0) with the window's size in pixels. |
| `SetWorldCenter(pt)`, `SetWorldScale(unitsPerPixel)` | Set the camera center or scale. |
| `SetCamera(worldPt, screenPt)` | Moves the center so `worldPt` appears at `screenPt`, keeping the scale. |
| `SetWorldRect(rect)` | Center becomes the rectangle's center; scale fits the rectangle. |
| `GetWorldCenter()`, `GetWorldScale()` | Current camera values. |
| `WorldToWindow` / `WindowToWorld` | Convert a float, point or rectangle between world and window coordinates. `WorldToWindow(point, layer)` also applies the parallax for that layer. |
| `DebugDrawRect` / `DebugFrameRect` | Draw a filled or outlined world-space rectangle. |

**Lifetime**
- Everything is returned by value except `GetWindow`. The window stays alive while any copy of that pointer exists.
- Every scene uses the same camera state.
- Scenes that draw in screen pixels (menu, pause, finish, the goal banner) switch to the window's default view before drawing. The goal banner switches the camera view back afterwards.

## EntityManager (one per scene)

Unchanged from project 2.

**Storage**
- One `ComponentStorage` per component type, kept in a `std::tuple`.
- Each storage holds packed data (`mStorage`), a used flag per slot (`mValid`) and a free list (`mFreeList`).
- Each entity has one index per component type in `mEntityComponentIndicies`, or `kNullComponent` if it does not have that component.
- An `EntityID` is the entity's index in `mEntities`. `mEntityValid` marks live entities.

**API**

| Function | Description |
|---|---|
| `EntityID CreateEntity(name)` | New entity with no components. Reuses a removed ID if one is available. |
| `void RemoveEntity(id)` | Removes all of the entity's components, marks the ID invalid and frees it for reuse. |
| `void AddComponent(id, c)` | Copies or moves `c` into storage, reusing a free slot if possible. Asserts the entity is valid and does not already have a `T`. |
| `void RemoveComponent<T>(id)` | Frees the entity's `T` slot. |
| `bool HasComponent<T>(id)` | Whether the entity has a `T`. |
| `T& GetComponent<T>(id)` | The entity's `T`. Asserts it exists. |
| `ComponentStorage<T>& GetComponentStorage<T>()` | Direct access for systems that visit one component type. Skip slots where `mValid[i]` is false. |
| `bool IsValid(id)` | Whether the ID refers to a live entity. |
| `size_t EntityCount()` | Number of live entities. |
| `begin()`, `end()`, `cbegin()`, `cend()` | Iterate over every slot in `mEntities`, including removed ones. Skip gaps with `IsValid(it->GetID())`. |

**Lifetime / validity**

| What | Valid until |
|---|---|
| `EntityID` | `RemoveEntity`. After that, the ID may be given to a new entity. |
| `T&` from `GetComponent` | The next `AddComponent` of the same type `T` on any entity, because the vector may reallocate. Also when the component or its entity is removed. |
| `ComponentStorage&` | Valid for the lifetime of the `EntityManager`, but references into it follow the `GetComponent` rules. |
| Entity iterators | The next `CreateEntity`, because the vector may grow. Systems must not create entities while iterating; `SpawnSystem` records requests and creates entities after its loop. |

---

# Components

All positions are in world pixels. A `LocationComponent` is the entity's top-left point. Sprite and collision rectangles are relative to it, so moving the location moves everything.

## SpriteComponent (changed in project 3)

| Field | Description |
|---|---|
| `SpriteID textureID` | Default sprite, used when not animated. |
| `Rect bounds` | Drawing rectangle relative to the location. |
| `bool worldSpace` | `true`: drawn through the camera. `false`: drawn in screen pixels (HUD). |
| `uint8_t layer = 128` | Parallax layer. Higher values are further back and are drawn first. The sky map is loaded on layer 200, and gameplay uses the default 128. |
| `sf::Shader* shader = nullptr` | Shader used to draw this sprite, or none. Non-owning; owned by the scene's `ShaderManager`. |
| `bool animated` | Whether to cycle through `animationFrames`. |
| `std::vector<SpriteID> animationFrames` | Frames in order. |
| `int nextFrame` | Index of the frame shown now. |
| `int frameCount` | Game frames the current animation frame has been shown. |
| `int maxFrame = 10` | Each animation frame is shown for `maxFrame + 1` game frames. |
| `float shaderTime` | Seconds of shader effect left. `CollisionSystem` sets it to 0.5 on the player when an acorn is collected. Each frame, `SpriteSystem` lowers it by 1/60 (never below 0) and passes `glow = shaderTime / 0.5` to the shader, so `glow` fades from 1 to 0 over half a second. |

## Other components (unchanged from project 2)

- **`LocationComponent`**: `Point2D loc`.
- **`MovementComponent`**: `Point2D velocity`, in pixels per frame.
- **`GravityComponent`**: `Point2D acceleration` added to velocity each frame; `int disabledTimer`, frames to skip gravity (used by dash).
- **`RespawnComponent`**: `Point2D loc`, where the player returns after touching spikes.
- **`CollisionComponent`**:
  - Flags: `staticEntity`, `doesDamage` (spikes), `onGround`, `onCeiling`, `onLeftWall`, `onRightWall`.
  - `Rect collisionBox`, relative to the location.
  - `Point2D previousLocation`, the location at the start of the frame.
- **`InputComponent`**:
  - `EntityID entity`.
  - Timers: `lastDash`, `dashTimer`, `wallJumpTimer`, `wallGraceTimer`.
  - `int wallSide` (-1 for left, 1 for right).
  - `keydown` and `lastKeydown` bitsets, used to detect newly pressed keys.
  - `bool initialized`, which is false until `KeyboardSystem` has filled the component once.
- **`CameraComponent`**:
  - `Point2D position`, the world point at the screen center.
  - `float worldUnitsPerPixel`.
  - `Rect hardExclusion` and `Rect softExclusion`.
  - `float speed`, the tween speed.
- **`CameraFollower`**: `EntityID entityID`, the entity to follow.
- **`CameraShake`**: `int frameLimit`, `Point2D offset`.
- **`ScoreComponent`**: `int score`; `SpriteID digitTextureID[10]`; `EntityID digitID[3]`.
- **`SpawnComponent`**:
  - `EntityID entityID`, `std::string spawnType`, `SpriteID spawnTextureID`.
  - `int timeToNextSpawn` and `int timeBetweenSpawns`, in frames.
  - `int totalSpawns`, the number of spawns left.

---

# Systems

## Gameplay systems, in run order

1. **`KeyboardSystem`**: Fills every `InputComponent` in its scene. In project 2 the engine did this; it is now a system, so every scene that reads keys adds it first. For each component, every frame:
   - Copies `keydown` into `lastKeydown`, so a key counts as "just pressed" when it is down now but was not last frame.
   - Reads every key into `keydown`. If the window does not have focus, every key counts as released.
   - On the component's first frame (`initialized` is false), also sets `lastKeydown = keydown`. This way a key held while a new scene opens, such as Esc when pausing, does not count as a new press in the new scene.
2. **`CollisionLateSystem`**: Copies each colliding entity's location into `previousLocation` before anything moves.
3. **`InputSystem`**: Turns keys into running, jumping, wall jumps, variable jump height and dash. Uses last frame's collision flags.
4. **`GravitySystem`**:
   - Adds gravity while falling.
   - Stops vertical velocity on the ground and ceiling.
   - Caps falling speed, with a lower cap while sliding down a wall.
5. **`MovementSystem`**: Adds velocity to location.
6. **`CollisionSystem`**: Clears the collision flags, then tests dynamic entities against every other entity.
   - **Player vs. static:** sets the side flags. If the static entity is spikes, the player respawns.
   - **Acorn vs. static:** the acorn bounces and loses speed (`kStarBounce`).
   - **Acorn vs. acorn:** the two are pushed apart and swap velocities, scaled down. A burst of 8 particles is emitted at the midpoint between their centres.
   - **Player vs. acorn:** the acorn is collected and removed, and the score goes up. The player's `shaderTime` is set to 0.5, which starts the purple flash.
   - **Feedback:** also triggers screen shake, the landing sound and the wall-slide sound.
7. **`ScoreSystem`**: Sets the three digit sprites from the score (0–999).
8. **`CameraSystem`**: Follows the player in x, applies shake, and updates the `WindowManager`.
9. **`SpriteSystem`**: Draws all sprites and particles (see below).
10. **`SpawnSystem`**: Counts down each spawner and creates acorns after its loop.
11. **`WinTriggerSystem`**: Sets the door shader's `tint` uniform every frame (1 when the score has reached the number of acorns in the level, otherwise 0), then checks whether the player is touching the goal.
    - With every acorn collected, it pushes the finish scene.
    - Otherwise it draws the "Collect all the acorns first" banner.
12. **`PauseTriggerSystem`**: On Esc, pushes the pause scene. It is always last, so the pause snapshot shows a fully drawn frame.

## SpriteSystem (changed in project 3)

**1. Build the vertex arrays.** For every entity with a `SpriteComponent` and a `LocationComponent`:
- Pick the current animation frame and advance the animation.
- Count down `shaderTime` and set the shader's `glow` uniform.
- Convert world-space sprites through `WorldToWindow(point, layer)`, which applies parallax and camera scale. Round positions to whole pixels.
- Append two triangles to a vertex array keyed by `(layer, shader)`. The texture coordinates point into the sprite sheet.

**2. Add particles.** Updates the `ParticleManager` and appends each particle as two triangles to the no-shader array of its layer (127 by default, so in front of gameplay). Each particle is a 6-pixel square tinted yellow, and its alpha fades with remaining life.

**3. Draw.** Draws layers from back (highest number) to front. Within a layer there is one draw call per shader, all using the sprite sheet texture.

**Result:** the whole scene is drawn in a handful of draw calls instead of one per sprite.

## Menu, pause and finish systems

**`MenuSystem`** (menu scene):
- Draws the forest title screen.
- START calls `StartGameplay`, which builds the gameplay scene and adds it.
- QUIT returns `kExit`, which empties the stack and closes the game.

**`PauseSystem`** (pause scene):
- Draws the snapshot, a dim layer, and RESUME and QUIT TO MENU buttons.
- RESUME and Esc return `kExit`.
- QUIT TO MENU calls `RemoveScene(2)`.

**`FinishSystem`** (finish scene):
- Draws the snapshot, a dim layer, static confetti, a "YOU WIN!" ribbon and a BACK TO MENU button.
- The button calls `RemoveScene(2)`.

**`UiHelpers.h`** holds the shared drawing and button code used by these scenes:
- Wooden panels, buttons, centered text and acorn icons.
- `ButtonList`, which handles keyboard and mouse input for a column of buttons.
- `JustPressed`.

---

# Map Loading

`LoadMap(scene, path, file, layer = 128)` reads the map format:

```
dictionary <1/2> [<bounding boxes if dictionary 2>] ... map origin tile size
```

**Placing tiles**
- For every dictionary character in the map, an entity is created at `origin + (col × tileWidth, row × tileHeight)`.
- Each one gets a location and a world-space sprite on the given layer.
- Characters not in the dictionary are empty.
- Goal tiles (`e` / `E`) get the `door` shader with `tint` starting at 0. The `door` shader must be registered with the scene's `ShaderManager` **before** `LoadMap` is called, which is why `StartGameplay` registers it first. `WinTriggerSystem` updates `tint` afterwards.

**Type 2 maps**
- Every tile except `S` also gets a static `CollisionComponent` with the dictionary's bounding box.
- `x` tiles are spikes.
- `S` tiles get a `SpawnComponent` instead of collision.

**Load order** (all in `StartGameplay`):
1. `newsky.map` on layer 200 (background).
2. `demo1.map`.
3. `doors.map`.

The number of acorns needed to win is the sum of every spawner's `totalSpawns`. It is counted right after the maps load.

---

# Known Limitations

- **Per-frame timing:** Movement and timers are per frame rather than scaled by elapsed time, so the game relies on the 60 FPS limit.
- **Collision cost:** Every dynamic entity is tested against every other entity each frame.
- **Draw order within a layer:** Draw order follows the `(layer, shader)` grouping, not creation order. Particles are in the no-shader group of their layer.
- **Shared shader uniforms:** A shader's uniforms are shared by everything drawn with it in one batch. This is fine for both current shaders: only the player uses `collect`, and every door tile should show the same `tint`. It would be a problem for effects that need a different value per sprite.
- **Fixed sprite sheet:** The sheet is a fixed 2048 × 2048 per scene, and each region is loaded from disk when it is first registered.
- **Frozen lower scenes:** Lower scenes do not redraw while an overlay is on top; overlays show a snapshot instead.
- **`RemoveScene(2)` assumption:** It assumes the overlay sits directly on top of gameplay.
