# Vehicles in Lua: a proposal (RFC)

As of 23.12.2026, on `staging` at `15fd46e6`. Nothing here is implemented yet: this is the plan to agree on before any code.

**The proposal.** The whole vehicle is described by a Lua package: its electrical schematic, its own laws of physics, its cab,
its look and its sounds. C++ keeps what happens between vehicles and with the track. In the end the game reads neither `.fiz`
nor `.mmd`.

**What the team is asked to decide** is in [Decisions](#decisions). The one that blocks the end goal is the rule of `AGENTS.md`
that every existing `.fiz` and `.mmd` is read the way it was.

## Why

A locomotive that behaves in its own way still needs a C++ class of its own and changes to shared code. The BR 285 (#1004, at
`1b66e9cc`) changes 72 files:

| Part of the PR | Files | Lines added |
| --- | --- | --- |
| Its own model, `physics/components/br285/` | 18 | 3368 |
| Tests and documentation | 17 | 7938 |
| Shared code: brakes, cooling, AI, cab, snapshots and others | 37 | 1296 |

The shared part is the problem. `dieselelectricmaincircuit.h` grows by methods for what one model does otherwise than the rest,
and the SM41, ST43, ST44 and SP32 each have about 1200 lines behind it.

What holds the vehicles back:

- **Closed lists of types**: 9 kinds of engine, the brake valves and the driver's valves are enums. An unusual vehicle pretends to
  be the nearest similar one.
- **Exceptions by name**: `train_type` has cases for the EMUs, ET22, ET40, ET41, ET42, EP05 and SN61 across the physics, the AI and
  the cab.
- **One order of the step** for every vehicle in `physics::Vehicle`.
- **A wide seam**: code outside `physics/` uses about 455 different members of a vehicle, about 250 of them in the cab and about 175
  in the AI (counted with a pattern search, so approximate; the two overlap).
- **`.fiz` holds tables of results, not a circuit.** A schematic with its electrical parameters can't be written in it, so the
  result is always an estimate hardcoded somewhere.

What there is to build on: LuaJIT with a sandbox (`scripting/luasandbox.h`), the fixed step of 10 ms (`physics.fixedstep`),
`eu07_core` as a separate library, the golden traces and the real vehicles of `tests/unit/data/fiz`, and `eu07_package_tool` as a
pattern for a tool with a command line and a window.

## Architecture

```mermaid
flowchart TB
    pkg["Vehicle package<br/>graph.lua, circuits/*.lua, blocks/*.lua,<br/>cab.lua, look.lua, sounds.lua, tests.lua"]
    gen["Generator<br/>checks units and loops, sets the order,<br/>makes one flat step function"]
    veh["Vehicle in Lua<br/>a state of its own for each vehicle, step of 10 ms<br/>drive, brakes, controls, protections, auxiliaries"]
    core["Game in C++<br/>couplers, air pipes along the consist, collisions,<br/>movement along the track, circuit solver"]
    users["AI, cab, sounds, screens,<br/>snapshots, network, black box"]

    pkg --> gen --> veh
    veh <-->|contract| core
    veh <-->|"named inputs, outputs and events"| users
```

### What stays in C++

The couplers, the flow in the brake pipe and the main pipe along the consist, collisions, derailment and the movement along the
track. No single vehicle owns them. A vehicle gives forces, moments and the flow of air into the node of its pipe; it gets the
speed, the pressure, the state of the rail, the line voltage and the weather. Wheel to rail adhesion is an ordinary block: the
default one uses the law of Polach, and a vehicle may put its own in its place.

### Blocks

A block has ports with units, parameters with their source, explicit state and a step function. The selective node of the ST44's
amplistat, with the numbers of `docs/st44-physics.md`:

```lua
return block {
  name    = "st44.selective_node", version = 1,
  inputs  = { U = "V", I = "A" },
  outputs = { F = "V" },
  params  = {
    r = { 0.0926, "V/A", source = "Domański, Ożóg 1984, fig. 5-5" },
    c = { 0.717,  "1",   source = "Domański, Ożóg 1984, fig. 11-9, point B" },
  },
  step = function(i, o, p, s, dt)
    o.F = math.max(i.U, p.r * i.I, p.c * (i.U + p.r * i.I))
  end,
}
```

- **`source` is required.** A parameter without one is marked `assumed`, and the tool lists the assumptions of a vehicle. The present
  game files aren't a source for new physics.
- **The library must not become the next shared mechanism.** Blocks are versioned and a vehicle pins the version. A change of
  behaviour is always a new version. A vehicle can also copy a block into its package and change it there.
- **No hidden behaviour.** What isn't in the graph of a vehicle, the vehicle doesn't do.
- **The graph is data, a block is code.** `graph.lua` is a plain table the editor can write safely; free code is only in `blocks/`.

### Electrical schematics

A schematic is carried over as it is: parts, terminals and connections, with parameters from the documentation. The currents and
voltages come from solving the circuit, so nobody types in a characteristic for each position of the controller. One motor branch
of the ST44, with the resistances at 15 °C of `docs/st44-physics.md`:

```lua
return circuit {
  name  = "st44.motor_branch",
  nodes = { "plus", "a", "b", "x", "minus" },
  parts = {
    P1  = contactor   { "plus", "a", coil = "P1" },
    M1  = dc_armature { "a", "b", R = { 0.02112, "ohm", source = "ED-118B: armature 0.013 + interpoles 0.00812" },
                        flux = "M1W", shaft = "axle1" },
    M1W = dc_field    { "b", "minus", R = { 0.0105, "ohm", source = "ED-118B" } },
    Rb1 = resistor    { "b", "x", R = { 0.023, "ohm", source = "Domański, Ożóg 1984" } },
    Sh1 = contactor   { "x", "minus", coil = "Sh1" },
  },
}
```

- **Power circuits** are solved in every step by an implicit nodal solver, with inductances and the electromotive force of the
  motors.
- **Control circuits** are the same kind of schematic: coils, contacts, interlocks and buttons under the numbers of the
  documentation. They are solved again only when a contact changes.
- **The solver is C++, the schematic is Lua.** The solver is plain mathematics that knows nothing of locomotives.
- **Faults come by themselves**: a blown fuse or a welded contactor is a change of one part, not a case in the code.

Some estimates stay, as books seldom give inductances and magnetisation curves. They are then explicit, belong to one vehicle and
can be replaced once a source turns up.

### Controls: from the player's hand to the contact

The player moves a lever, and the lever closes contacts of the schematic.

1. **A source** gives an intent: keyboard, mouse, gamepad, a desk over UART or ZMQ, the network, the AI.
2. **A control** is a block with detents, a return spring, a travel time and mechanical interlocks. It gives its real position.
3. **Contacts and valves** follow the position, by the switching table of the documentation.
4. **The circuit or the air** responds, and the effect comes back to the player through the outputs.

```lua
controls = {
  master = lever  { role = "master_controller", positions = 15,
                    blocked_by = { reverser = "neutral" },
                    contacts = "tables/master_contacts.csv" },
  horn   = button { role = "horn_low", spring_return = true, drives = "horn_valve" },
}
```

- The names of today's 465 user commands become roles, so the key bindings and desks players have keep working.
- An unusual control needs no C++; it shows up in the list of bindings by itself.
- The AI works the same controls as the player, with the same interlocks and times.
- Multiple-unit control goes through named wires of the coupling: a button in one vehicle feeds a coil in another.

### Outputs: sounds, gauges and screens

Any signal, state of a block, current or voltage can be bound to any output: a gauge (through an instrument block with damping, range
and error), a lamp (the voltage across the bulb), a sound, a screen script, a part of the model, smoke, an external desk.

```lua
outputs = {
  ammeter  = needle { model = "am1", from = "gauges.Am1.reading" },
  p1_close = sound  { on = "P1.closed", gain = function(e) return e.strength end },
  blower   = sound  { loop = "blower", pitch = "blower.speed_ratio", gain = "blower.flow_ratio" },
}
```

- **Events aren't lost.** A contact that closes and opens between two frames leaves a record with its time and strength.
- **Outputs only read.** A sound or a picture never affects the physics. An instrument that controls something, such as a contact
  manometer, is a part of the schematic.
- Outputs are worked out only for vehicles somebody sees or hears; the physics is the same either way.

### The AI driver

The AI stops asking for the type of the engine. The package has a driving profile: a function that turns the force asked for and the
state of the vehicle into positions of the controls, and a list of what the vehicle has (sand, dynamic brake, field shunting).

### Running

- The generator joins the graph into one flat function. An algebraic loop is an error unless the author puts a delay or an
  implicit block in it. Stiff parts get substeps (`rate`).
- State is explicit, so snapshots, the network and the black box handle any vehicle without code of its own.
- A failing script doesn't end the game: the vehicle loses traction, applies the emergency brake, and the log names the block. NaN and
  infinity don't pass the contract.
- Time and random numbers come only from the game. The sandbox is that of the screens: no `io`, `os`, `ffi` or `require`.
- One pinned LuaJIT everywhere, 2.1. Today Windows has 2.0 and Linux and macOS take the package of the system.

## Editor and generator

One tool, `eu07_vehicle_tool`, with a command line (`new`, `check`, `run`, `compare`, `convert`, also for CI) and an ImGui window, on
the same `eu07_core` as the game.

- **Templates** for wagons, diesel-electrics, diesel-hydraulics and mechanicals, resistor and inverter electrics, multiple units and
  steam locomotives. A template is copied, not inherited.
- **A schematic sheet** with electrical symbols and live currents and voltages, and a canvas for the graph with subgroups.
- **A test bench**: starting, braking, tractive effort, idling, with the points of the documentation on the plot and the
  difference in percent.
- **A test desk**: working the controls, recording a run and replaying it after every change.
- **The path of a signal** from the lever through contact and coil to the force, the gauge and the sound; controls with no effect and
  outputs with no source are pointed out.
- **Undo, redo and Esc** from the first version.

## Stages

Each stage is its own pull requests to `staging`. The next starts once the condition is met; stages 1 and 2 can go in parallel.

| Stage | Scope | Done when |
| --- | --- | --- |
| 0. Agreement | This document, the contract, the cost of today's physics per vehicle measured | The team agrees, the end of `.fiz` and `.mmd` included |
| 1. Lua runtime | One LuaJIT, a state per vehicle, limits, snapshots, the circuit solver | The same result on Windows and Linux; a run goes on identically from a snapshot |
| 2. Contract | The AI, cab, sounds and screens read and control a vehicle through named inputs, outputs and events; behind them still `physics::Vehicle` | Golden traces unchanged, number for number |
| 3. Pilot | A freight wagon and the ST44 wholly in Lua, from the schematic | Within 5% of the book and 1% of the C++ model; driven from the cab with every control, gauge and lamp bound; the AI drives the test scenario |
| 4. Tool, version 1 | `check`, `run`, `compare`, plots, parameters, a view of the graph | The ST44 can be tuned and checked without starting the game |
| 5. Package for `.mmd` | Cab, models, animations, sounds, the converter | The objects loaded are the same from both formats for every vehicle in the SVN |
| 6. Package for `.fiz` | The converter; the old C++ model fed from a Lua table | Golden traces unchanged; no `.fiz` in the game data |
| 7. Full editor | Canvas, schematic sheet, templates, live view | Someone who doesn't know C++ makes a wagon and a simple locomotive |
| 8. Rebuilding the fleet | Vehicles to blocks of their own, as documentation allows | Each vehicle within 5% of its documentation, with tests in its package |
| 9. Removal | The readers, the old model, `TEngineType`, `train_type` | No vehicle in the SVN uses them and one full release has passed |

The ST44 suits the pilot because `staging` already has its description from the book, its tests and a C++ model to compare with.
Open physics pull requests, the BR 285 included, are worth finishing in C++: their tests become the reference for the Lua version.

## Migration and compatibility

| Path | For | Numbers from | In the package |
| --- | --- | --- | --- |
| Rebuilt | Vehicles with a book, a manual or measurements | Written sources only | `physics = "blocks"` |
| Converted | The rest, for the time being | The present `.fiz` | `physics = "legacy"` |

A converted vehicle drives exactly as it does today and doesn't pretend to be new physics. Its only purpose is to keep the fleet
running until each vehicle has a model of its own.

- Vehicle entries of the `.scn` don't change. The game looks for a Lua package under the name of the present `.mmd` and reads the old
  files when there is none.
- Until stage 9 the readers of the old files stay, and `physics.luavehicles` in `eu07.ini` turns the Lua vehicles off.
- Add-ons from outside the SVN go through `convert`, which stays in the tool for good.
- `model/TextModelsAhead.cpp` and `world/scenarioindex.cpp` handle these files too. StarterNG has to be checked; it wasn't
  part of this review.

## Cost

A prototype outside the game, interpreter only, on one core of a 2.3 GHz Xeon. The locomotive has 6 motors, 20 reservoirs and 24
relays, the wagon 8 reservoirs and 24 relays; the time includes exchanging 60 signals with C.

| LuaJIT | Locomotive [µs/step] | Wagon [µs/step] |
| --- | --- | --- |
| 2.0 (the commit CI pins) | 4.5 | 1.8 |
| 2.1 | 3.9 | 1.8 |

600 vehicles, 60 of them locomotives, each with a state of its own, took 17% (2.0) to 29% (2.1) of one core. Full models will be
several times larger than the prototype, so stage 3 measures it again in the game. The JIT compiler stays off at first: the
instruction limit doesn't work in compiled code, which is why the Lua screens run without it.

Solving one dense system of a circuit takes 1.6 µs in C and 20.6 µs in Lua for 24 nodes (4.9 and 56.1 µs for 40), and a nonlinear
circuit needs several solutions a step. That is why the solver is C++.

Not measured: the cost of today's C++ physics. Not known: the number of vehicles to migrate, as the SVN wasn't available for this
review.

## Risks

| Risk | Guard |
| --- | --- |
| The AI depends on the inside of the physics | The contract comes before the pilot; scenarios in CI |
| Different LuaJIT versions drive differently (0.3% in a current of the prototype) | One pinned version with its mathematical functions built in |
| The block library becomes the next shared model | Pinned versions, copying into the package |
| Unstable models | Substeps, the implicit solver, checks at the contract, a long run in `check` |
| Two kinds of physics for many releases | The old model frozen after stage 6, a count of `legacy` vehicles |

## Decisions

1. **Compatibility**: after stage 9, may `.fiz` and `.mmd` be read by the converter only? This changes the rule of `AGENTS.md`, and
   without it the formats can't go. Proposed: yes.
2. **The border**: do the couplers, the pipes along the consist and collisions stay in C++? Proposed: yes.
3. **LuaJIT 2.1 on every platform?** Proposed: yes; the 2.0 line doesn't support ARM64.
4. **The editor**: a separate tool or a mode of the game? Proposed: a separate tool, with a live view in the game.
5. **The ST44 schematic**: whether a complete one is available, with the control circuits and contact numbers, is still open. Until
   then the pilot starts with the main circuit.
