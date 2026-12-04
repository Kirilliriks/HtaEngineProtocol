# Working on EngineProtocol

## Everything found in the engine goes into EngineProtocol
Every engine function, class, structure (and its fields) and global variable found while
investigating hta.exe is added to EngineProtocol, whether something uses it yet or not. Notes,
code comments and chat are not enough: EngineProtocol is the map of the engine, and what is not
in it gets lost and has to be found again.

Where it goes:
- **The engine data file** (`src/game_files/engine/hta-en-steam-1.03.toml`), always. Put it in
  the section of its engine class (`[objects]`, `[prototypes]`, `[vehicle-prototype]`,
  `[server]`, `[level]`, `[game]`, `[vehicle]`, `[gun]`, `[trigger]`, ...; add a section for a
  class that has none), with a comment saying what it is, its C++ signature when known, and
  where it was seen (callers, the instruction that reads a field). A comment names another
  entry as `[section] key`, not by its address: comments describe the engine and hold in every
  build, addresses are entries' values, which `engine-protocol-analyzer` moves to another build
  (an address with no entry yet may stay in a comment, the analyzer translates it, but its own
  entry is better):
  - a function: `name = { address = 0x..., code = "..." }`, `code` being its first whole
    instructions (at least 5 bytes). EngineProtocol checks every such entry against the running
    hta.exe, so a wrong address is noticed at once;
  - a field: `name = 0x...` (its offset in the object), with its type;
  - a constant or a field that an instruction of a listed function holds (an immediate, a
    displacement): `name = { value = ..., in = "section.key" }`, the function's entry, so
    `engine-protocol-analyzer` reads it in another build; a plain `name = ...` it can only copy,
    unverified;
  - a global variable: `name = 0x...` (its address);
  - a class or structure: the section's comment (its name in hta.exe, its size, its function
    table, its source file from the engine's assertion strings).
  A function EngineProtocol patches goes to `[hooks]`, with the section of its class pointing
  there. Its `code` is what CodePatcher moves into the trampoline: it must end where an
  instruction ends and hold no relative jump or call (`E8`, `E9`, `EB`, `7x`, `0F 8x`).
- **The C++ code**, only when something uses it: an engine class in
  `src/native/engine-protocol/engine` (hooks and events), a method of the matching SDK object in
  `src/native/engine-protocol-sdk/objects` (fields read through the engine types), a value
  in `Protocol`. Nothing unused is written into the code.
- **Engine wrappers stay.** A method of an SDK object (`EngineVehicle`, `EngineObject`, ...) that
  safely reads one of the engine's fields or runs one of its functions (a getter such as
  `EngineVehicle::GetCursorTarget`) is kept once it is written, even when nothing uses it any
  more: it is part of the map, and the next feature may need it. "Remove unused code" means the
  extensions' own code, not these.

Write down only what was seen in hta.exe. A guess is marked as one (`?`), or left out.

## Engine data and the API
- Addresses and offsets live only in the engine data file; the C++ code written by hand has none.
- **The engine types.** The engine's classes are C++ structs (`src/native/engine-types`, one header per class at the
  path of the game's own source file, e.g. `truxx/Server/Objects/Vehicle.h`): their known fields at their offsets,
  their function table's methods, their constants, read as `hta::Vehicle::At(address)->throttle`. They are written
  by `src/engine-types/generate_engine_types.py` from `src/engine-types/schema.toml` - which data file key is which
  field of which class, and its C++ type - and the data files, never by hand; the build fails when a written file is
  not what they make. A key must have the same value in every build's data file (one compiled layout fits them all),
  and EngineProtocol uses no data file whose value differs from the compiled one. Code that reads an engine class's
  field uses its engine type; a field goes into `schema.toml` under the class whose object has it (the class that
  reads and writes it in its own LoadFromXml / SaveToXml, as disassembled from hta.exe), not under a base whose other
  subclasses keep something else there. A class's base is the parent its class descriptor names (`[classes]`: an
  object's function table leads to its class descriptor, which has the class's name and a function returning its
  parent's descriptor) where the fields agree with it; where they do not (the application object's root window lies where a Wnd base has fields), the class is
  listed without that base. The generated struct derives from its base's (`struct Vehicle : ComplexPhysicObj`) and
  holds only its own fields, behind its base's last known field: an own field below that is a base's and refused. A
  class whose source file hta.exe does not name gets its family's folder and
  `source-guessed = true`. What differs between builds is never compiled: a non-virtual method (`functions`, its
  key a `{ address, code }` entry) or a global variable (`globals`) of a class is called and read at the running
  build's address, which Protocol reads with the data file (`EngineTypes::addresses`, engine-protocol.dll only), each
  by its name (`EngineTypes::Address`, generated in the table's order: a new one changes no other class's header).
- New fields of the C API structs (`EngineProtocolApi.h`) go at their end, and the API's minor
  version goes up, so extensions built against an older API keep working.

## Extensions know the engine only through EngineProtocol
An extension (e.g. multiplayer-extension) holds no engine data of its own: no addresses, offsets,
engine function names or signatures, and no engine-internal values such as the format of the
names the engine gives its objects - not in code, and not in comments. Whatever the extension
needs from the engine is first defined in EngineProtocol (the engine data file, then an engine
class, an API function and an SDK method or constant) and the extension uses that.

## Names: the game's class, EngineProtocol's hooks, the SDK's view
One game class has up to three C++ names, each for one role:
- `hta::Vehicle` (`src/native/engine-types`): the game's object itself, its fields and methods (the engine types).
- `Engine::VehicleHooks` (`src/native/engine-protocol/engine`): EngineProtocol's own code for that class - the
  patches of its functions that raise the events, and the routines the C API and the hooks need. An engine-layer
  class named after a game class takes the game class's name and the suffix `Hooks` (`TownHooks`, `GunHooks`,
  `ObjContainerHooks`); one with no game namesake keeps its own name (`Texts`, `UserInterface`).
- `EngineVehicle` (`src/native/engine-protocol-sdk`): the class as an extension sees it, through the C API.

## Engine code is reached only through CodePatcher
Every patch of an engine function, every call of one that C++ cannot call directly, and every
piece of machine code EngineProtocol needs (trampolines, adapters) goes through
`memory/CodePatcher`. No other file allocates executable memory, writes code or builds call
thunks of its own (`VirtualAlloc`, `VirtualProtect`, hand-written bytes).
- A function with a C++ calling convention: `CodePatcher::Install(function, &Replacement,
  original, error)`, the replacement with the engine's signature (`__thiscall` as `__fastcall`
  with an unused `edx`).
- A function that takes arguments in registers C++ does not use that way (e.g. `eax`): describe
  them with a `CodePatcher::RegisterConvention` and use `Install(function, convention, ...)` to
  patch it or `MakeCaller(address, convention)` to call it; the C++ side is then plain
  `__stdcall` with the register arguments first.
- Something neither covers: extend CodePatcher, so the next engine function of that kind needs
  no new mechanism.

## Catch changes, do not poll them
Nothing checks every tick whether the engine changed something (a field read each frame to see
whether a script switched it, then set back). Where the engine makes the change, EngineProtocol
patches it and raises an event (blockable when the change may be refused), and the extension
listens to that event. Per-tick work is only for what really changes every tick (positions,
driving).

## Repeat the game's own logic
The game's rules are the engine's, and only the engine's code runs them. Where co-op (or any
extension) has to do what the game itself does - a workshop's repair, refuel or exchange, a
purchase, a price, a drop - EngineProtocol finds the engine function the game's own window or script
uses for it (reverse-engineering hta.exe until it is known) and lets the extension run that (an API
function and SDK method). Neither EngineProtocol nor an extension re-creates a game rule by hand
(prices summed or rounded its own way, "what the money pays", health or fuel written to imitate a
service): a copy misses steps and drifts from the game. A routine bound to the player's truck or
money runs for another truck by making it the player's truck for the call (SetPlayerVehicleStandIn,
the owner's money in place, both put back after it), not by a copy. An extension writes its own logic only for what co-op
adds (sync, checks, refusals) or where the engine's function cannot fit co-op, and says why in a
comment.

## Texts by id, in the player's language
Everything an extension shows a player (a window's caption, a status line, a message, a popup) is a
text id of its own text files (`data\extensions\<name>\text\en.xml`, `ru.xml`, ...; ids with the
prefix `ep_` and the extension's short name, e.g. `ep_mp_` for multiplayer-extension), shown with
`EngineTexts::Get` / `Format` or `^id^` in a layout file, never text written into the code. Between games (the network) only ids and their arguments
travel - the game's own names (a reply's, a quest's, an object's) or the extension's text ids -
never a text made for showing: each game shows them in its own language, so players of different
languages play together. Only what a player types (a chat line, a name) goes as text. The logs stay
English.

## Comments are technical
EngineProtocol and its extensions are written for a wide audience (they are meant to become open
source), so code comments, and the engine data file's, are written for any developer who reads the
code without knowing its history. A comment says what the code does and why, in technical terms:
the engine's behaviour, the data, the invariant kept, the case handled, the reason a simpler way
does not work. It does not tell how the code came to be:
- no people's names, no "X's rule", "X's bug", "as X asked";
- no dates, version numbers, thread or chat references;
- no "now", "no longer", "used to", "the old way": describe what the code does, not what it did.
That history belongs in the commit messages.

Write for a reader new to the project:
- Use complete sentences and plain words, and say who does what.
- Do not repeat the code. Say what it cannot show: why, the case handled, what must stay true.
- State what is known about the engine as seen in hta.exe, and mark a guess with `?`.

Not:
```
// in it (not only its child: what the "take" moved into a trunk still names the chest its
// parent, so a chest a take left half full looked as full as before - Alex's ghost items)
```
But:
```
// in it, not only its child: the "take" leaves the parent id of what it moved into a trunk
// unchanged, so the parent id alone counts taken items as still in the chest
```
