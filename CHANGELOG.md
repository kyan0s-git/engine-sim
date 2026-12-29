# Changelog

All notable changes to this project are documented in this file. Version
0.2.0 is the first release of this fork; earlier versions were released by
Ange Yaghi in the [original repository](https://github.com/ange-yaghi/engine-sim).

## [Unreleased]

### Two-stroke engines
- `add_two_stroke` turns the cylinders of a piston engine into
  crankcase-scavenged two-strokes: ports uncovered by the piston, reed
  valve, exhaust power valve and an expansion chamber whose pressure waves
  are simulated along the pipe. See the scripting guide.
- New engine: 125 cc two-stroke kart
  (`assets/engines/two_stroke/kart_125.mr`).

## [0.6.1] - 2026-11-18

### Gearbox
- The automatic gearbox sat on the rev limiter, sometimes for seconds,
  when the tires spun: it waited for the road speed to reach the shift
  point. It now reads the driven wheels like a real gearbox, keeps every
  shift point under the rev limit (and a soft limiter's band, even after
  the limit is lowered in a tune), shifts after a quarter second on the
  limiter even in its manual mode, and holds a gear for a moment after
  an upshift instead of dropping straight back.

### Sound
- Choppy, stuttering sound with heavy engines (the F1 engine above all):
  when the computer couldn't simulate in real time, playback ran past the
  written audio and replayed a second-old fragment. Gaps are now a soft
  fade, and the simulation frequency is lowered automatically (to no
  less than half the engine's setting, with a message) until the
  simulation keeps up, and raised again when there is room.
- Turbochargers: the whistle was two tones a fifth apart, heard even at
  idle and nearly as loud as the exhaust. It is now one band of rushing
  air with a faint tone, heard only on boost and well under the exhaust,
  with inlet hiss that follows the air flow, and the turbine smooths the
  exhaust note.
- Blow-off valves hissed through every overrun and at idle (the valve
  stays open while the compressor spins); they now give a burst when
  boost is released that dies away over about a second instead of
  stopping dead.
- The turbo whistle and hiss are quieter outside the car (weighted for
  the ear they were as loud as the whole exhaust); the driver's seat and
  engine bay are unchanged.
- Wastegates are heard: gas let around the turbine isn't smoothed by it,
  so the exhaust gets rawer as the wastegate opens on boost. An external
  wastegate can vent through a screamer pipe (the raw, unsilenced rasp,
  as before but now made from the engine's own exhaust pulses) or back
  into the exhaust: Designer > Forced induction > Wastegate vent, or
  `wastegate_vent: "atmosphere"` / `"exhaust"` in scripts.
- The F1 engine uses a milder exhaust response (the rawest one rang
  metallically at its engine speeds).
- Turbo flutter: without a blow-off valve (Designer > Forced induction >
  Blow-off valve > None, or the Blow-off valve checkbox in the tuning
  window) the compressor now surges when the throttle shuts. It was
  offered before but never happened. The surge is simulated after
  Greitzer's model of compression systems (the air in the ducts against
  the charge volume and the compressor's pressure curve), so its pace
  follows each engine's turbo and pipework, and each burst brakes the
  wheel. Each burst is a short "tu" at the wheel's rotation frequency
  (set from the whistle, 12.7 times higher, as measured), falling as it
  slows; when the throttle reopens the last one rings out. Measured
  against a recording of a tuned 2JZ: pulses 75-95 ms apart, a tonal
  note at the shaft speed (the whistle there was 12.6-12.9 times the
  burst pitch: a 6 + 6 blade wheel), about a second long, fading 10 dB,
  louder than the engine in its band.
  Settings > Audio > Turbo flutter: "As simulated" or "Pronounced" (a
  more ringing note).
- The blow-off valve and flutter follow how loud the engine was just
  before the lift, not the quiet overrun after it.

### Fixes
- The boost controller made the wastegate oscillate: the boost swung
  between about 87 and 127 kPa around a 110 kPa target five times a
  second (heard as a throb, and felt as a surging engine). It read the
  raw, pulsing pressure, opened fully at 15 % over the target, and its
  integral started pinned at its limit. It now reads a filtered sensor
  with a gentle proportional term, a trim that doesn't wind up, a
  pneumatic actuator's pace, and starts opening before the target as the
  turbo comes on boost; the presets now hold their target without
  tripping the ECU's overboost cut.
- Roots and twin-screw superchargers built 190 kPa of boost at half
  throttle, more than at full: the bypass valve opened only on manifold
  vacuum.

## [0.6.0] - 2026-11-17

### Crashes and freezes
- Random crashes that grew more likely the longer the app ran: the
  graphics library's error tracking kept one call stack for the whole
  program, and the simulation thread (writing the audio) and the main
  thread (rendering) both pushed and popped it. Lost updates let its
  level run outside the array. Found with ThreadSanitizer; the stacks are
  now per thread and bounds checked.
- A freeze and memory corruption: the crankshaft's cycle angle could come
  out exactly equal to the cycle length, which the simulator used as an
  index one past the end of an array and then looped forever.
- Designs whose physics blow up (found by running hundreds of random
  designs) sent NaN to the ECU, whose map lookup then read outside its
  table. Lookups are NaN-safe; the simulator stops at the first
  non-finite engine speed and the app restarts the engine with a message
  (with the ignition off if it keeps happening).
- More lookups guarded the same way (Wankel rotor faces, filters).

### Accelerator pedal
- The pedal was far too sensitive: on the LS3 at 3000 rpm 10 % pedal gave
  80 % of the torque and 20 % gave 94 %. The ECU now works like a modern
  drive-by-wire car: the pedal asks for a share of the torque (10 % pedal
  is about 5 %, half pedal about 40 %) and the ECU opens the throttle as
  far as that takes at the current engine speed, learning how the engine
  breathes as it runs (against the charge pressure on boosted engines).
- Pedal response in Settings > Driving: progressive (default), gentle,
  linear, sport, or direct (the old behaviour). The map can be edited in
  the ECU window's new Pedal tab and is saved with tunes.
- Q, W, E, R are now 10, 25, 50 and 100 % pedal.

### Sound
- Every exhaust was low-passed at 1.9 kHz whatever the simulation rate,
  which removed the rasp and crackle of a real exhaust; it is now limited
  only by the simulation rate (up to 7 kHz).
- The output leveler jumped to each new peak within one sample (an
  audible step) and recovered in 0.4 s, which pulled idle, part throttle
  and full throttle to the same loudness. It is replaced by a look-ahead
  stage that keeps the loudness differences (idle about 10 dB below full
  throttle) and a soft clipper instead of a hard limit.
- New layers, after how Gran Turismo, Forza and Assetto Corsa build car
  sound from separate sources: induction roar that follows the throttle
  opening, valvetrain ticks, exhaust rasp that grows with load, and pops
  and crackles on the overrun (adjustable, off to aggressive).
- Listening position: outside behind the car, the driver's seat (the
  exhaust muffled and booming through the cabin, the intake and engine
  through the firewall) or the engine bay. K cycles through them.
- Turbocharger whistle: it reached only a sixth of its level on full
  boost and was masked by the exhaust, and was close to a pure tone. It
  is now mostly rushing air in a narrow band at the whistle pitch, with a
  faint drifting tone, pulsing with the exhaust and rising with the shaft
  speed.
- `engine-sim-drive --wav <file>` renders the sound offline; `--rev`
  free-revs the engine; `--perspective` and `--crackle` set the sound.

### Engine library
- 14 more engines: Ferrari F106 V8 (flat-plane crank), BMW S70/2 V12
  (McLaren F1), Nissan RB26DETT, Honda F20C, Lexus 1LR-GUE V10, Ford
  Coyote 5.0, Ferrari F140 V12, Bugatti W16, Mazda 26B four-rotor, Audi
  2.5 TFSI five, Cosworth DFV, Toyota 4A-GE, Subaru EJ257 and Volkswagen
  VR6. Checked on the dyno against their published power (most within
  10 %; the DFV makes about 390 hp of its 480, as the combustion model
  slows above 10,000 rpm).
- Designer: a friction setting for the engineering model (racing engines
  run around 0.5x).

### Fixes
- After revving in neutral the engine hung at about 4000 rpm instead of
  returning to idle (the idle "dashpot" added in 0.5.0 held itself up).
- Roots superchargers from the designer made about 50 % more boost than
  the target.
- The F1 preset's idle opening was so wide that the throttle hardly
  closed; it now engine-brakes.
- Rows in the designer's forced induction tab overlapped and hid
  controls.

### Tools
- `engine-sim-script-check --random-designs <count> <dir>` builds and
  runs random designs across the designer's ranges (a stress test);
  `--regenerate` rebuilds designed engines from their design lines.

## [0.5.0] - 2026-10-30

### Beginner and Advanced modes
- A welcome screen on first start lets you pick Beginner or Advanced; the
  switch at the top right changes it at any time.
- Beginner mode shows a simple control panel (throttle presets, gear,
  brake, dyno, launch test) and the main gauges, drives with the automatic
  gearbox, and opens the designer with pictures of the design: the layout
  seen from the front, the cylinder to scale, the cam or port timing and
  the turbo or supercharger plumbing.
- New toolbar: one-click Start/Stop engine (holds the starter until the
  engine runs), automatic gearbox, dyno, and the Engines, Designer, ECU,
  Launch test and Tuning windows, plus update status with an Install
  button.

### ECU tuning
- An ECU now runs the engine: ignition, fuel (lambda) and boost maps over
  engine speed and manifold pressure. The stock maps reproduce the engine
  script exactly.
- Map editor with a heat map and the live operating point, an editable
  table, whole-map adjustments and reset to stock.
- Hard or soft rev limiter, launch control, overboost cut, idle speed
  control, anti-lag.
- Ready-made Economy, Performance and Race tunes; tunes can be saved per
  engine (and load with it), copied and pasted.

### Automatic gearbox
- Shifts at speeds from shift maps over throttle position; full-throttle
  upshifts can be optimized from the dyno curve so that each shift keeps
  the wheel torque highest. Shifts cut the power and work the clutch.
- The Up/Down keys request shifts in either mode.

### Launch test
- Times 0-60 mph, 0-100 km/h, 0-200 km/h and the quarter mile from a
  standing start, automatic or manual, with or without launch control,
  and keeps a table of runs.
- The car's acceleration is limited by tire grip on the driven wheels:
  drivetrain (RWD, FWD, AWD) and tires (street to drag slick) are part of
  a design. `engine-sim-drive` runs the same test from the command line.

### Turbochargers and superchargers
- New sound: turbo whistle that rises with the shaft speed, intake whoosh,
  compressor surge flutter without a blow-off valve, vented or
  recirculating blow-off valve, external wastegate, and Roots/twin-screw
  lobe whine.
- More options: blow-off valve type (vented, recirculating, none),
  electronic boost control or wastegate spring only (boost creep), external
  wastegate, twin-scroll turbine, whine/whistle pitch.

### Fixes
- Updater on Windows: the update check failed with "curl: no URL
  specified" (a newline in the command line), so updates never installed.
  Installs found from SDL's base path with a trailing separator looked
  unpackaged. When an installation can't be replaced in place the platform
  installer is downloaded and opened. The release workflow now installs
  the latest release with the new build on each platform.
- The dyno no longer switches itself off at the end of a sweep; a gear
  change restarts the sweep.
- Tuning window rev limit, mixture and boost sliders now move the ECU's
  maps (the ECU used to override them).

### Stress testing
- Every preset was run through standing starts (manual, automatic, the
  Race tune and launch control) with the new drive tool, which now also
  reports the boost target, limiter, shift and overboost events. This found
  and fixed: upshifts during wheelspin into a gear too tall to pull, the
  overboost cut reacting to single intake pulses (rotaries and small
  engines cut over and over; it now reads a filtered pressure and ignores
  shifts), and the launch clutch bogging engines with little low-speed
  torque (it now slips to hold a launch speed, like a torque converter).
- Air drag, rolling resistance and the brakes never acted on the car: the
  drag constraint's force limits had the wrong sign, so the solver could
  only push the car forward and clamped that to nothing. Cars now coast
  down and brake (designed engines get brakes good for about 0.9 g).
- With the brakes working, stops on the automatic exposed stalls: shifts
  off throttle no longer cut the ignition, the clutch lets go near idle,
  and the idle control has a dashpot and catches an engine sagging far
  below idle.
- Launch control below the clutch's launch speed left the car standing.
- Windows updater: extraction picked up Git's GNU tar from the PATH, which
  reads "C:" as a host name; Windows' own tar and curl are used by path.
- `engine-sim-drive --brake-at <s>` lifts and brakes to a stop and reports
  whether the engine stalled.

## [0.4.0] - 2026-10-15

### Turbochargers and superchargers
- Single, twin and sequential turbochargers and Roots, twin-screw and
  centrifugal superchargers. The compressor fills a charge-air volume that
  the throttle draws from; turbines are driven by the exhaust and spool up
  (turbo lag comes from the exhaust energy available); superchargers load
  the crankshaft with their drive power.
- Wastegate, blow-off valve, supercharger bypass valve and intercooler.
- Compressor whine and blow-off noise in the sound; turbines muffle the
  exhaust a little.
- Boost gauge, turbo speed, wastegate and charge air temperatures in the
  instruments; boost, drive ratio, intercooler and blow-off valve in the
  tuning window.
- Script nodes `turbocharger()`, `supercharger()` and
  `add_forced_induction()`; the dyno tool prints the boost, turbo speed and
  exhaust pressure at every point.

### Engine designer and library
- New layouts: W engines (two narrow-angle V's or three banks) and rotary
  (Wankel) engines with one to four rotors and port timing.
- Firing orders can be entered; the valvetrain type, the exhaust sound and
  forced induction are part of a design.
- Engine library (Ctrl+L): presets of the Honda K24, GM LS3, Toyota
  2JZ-GTE, BMW B58, the 2026 Formula 1 V6, Chevrolet small-block 350,
  Chrysler 426 Hemi, Mazda 13B-REW, Porsche M97.74 and a Volkswagen W12,
  to load as they are or customize; saved engines can be loaded, edited,
  duplicated and deleted. *Save as* in the designer.
- The script checker can validate the presets (`--presets`), which CI now
  does.

### Performance
- The simulation runs on its own thread, so the frame rate no longer drops
  with the cost of the physics. On a slow test machine the frame rate went
  from 8 to 18-22 fps and audio dropouts from 11 per run to none.
- The simulation speed no longer jitters from frame to frame (the audio
  queue was corrected by half of its error every frame).
- When the physics can't keep up the simulation catches up in short slices
  instead of freezing the interface for up to 200 ms.
- The Performance tab breaks the frame time down (interface, waiting for
  the simulation, engine view, presenting); `ENGINE_SIM_PROFILE=1` logs it.

### Engine view
- Realistic style (default): machined aluminium pistons, steel rods and
  crank with turned faces, polished pins, a honed cylinder bore, heat-tinted
  exhaust valves and an iron block, shaded per pixel from the flat 2D
  parts. The classic flat theme colors remain available (Settings > Display
  or View > Realistic engine view).
- The front rotor of a rotary engine was drawn behind the rear one.

### Fixes
- Ctrl+, (Cmd+, on macOS) opens the settings wherever the focus is; it only
  worked while an interface window had focus.
- Shader programs were destroyed after their shaders at exit (use after
  free).

## [0.3.1] - 2026-10-14

### Audio
- Fixed crackling. The synthesizer rendered at most once per frame and kept
  only 45 ms of audio ready, so any frame slower than about 22 fps ran the
  output dry; it now renders continuously as input arrives.
- When the output did run dry, the sound card replayed the last second of
  audio from its loop buffer. It now plays silence instead, which also
  removes the loop of old sound while paused, loading an engine or dragging
  the window.
- The simulation follows the measured frame time and keeps a steady amount
  of audio queued (it assumed at least 30 frames per second), and the
  output buffer grows with the frame time on slow computers.
- The level limiter no longer overshoots: about 3% of samples were hard
  clipped at full throttle. Peaks are now held below full scale.
- Fixed a race between the simulation and the audio thread that could drop
  a block of audio.
- Without an audio device the simulation keeps running in real time.

### Interface
- The rev limiter is shown in the engine view and the combustion readout,
  together with the share of cycles that fire. The instrument readouts are
  averaged over half a second instead of jumping between the firing and
  cut cycles.
- Fixed the Dear ImGui "conflicting ID" warning on the analysis panel (the
  cylinder selector and the cylinder plot shared an identifier) and made
  menu entries unique when user and bundled engines share a folder name.

## [0.3.0] - 2026-10-14

### Installers
- Windows setup program (per-user install, Start menu and desktop
  shortcuts, uninstaller), macOS disk image, Linux AppImage and Debian
  package, alongside the portable archives.
- Application icon on all platforms.
- The AppImage updates itself; the Windows installer's entry in the list of
  installed programs follows in-app updates.
- `engine-sim-dyno` finds the installation's data without `--data`.

### New user interface
- Rebuilt with Dear ImGui and ImPlot: menu bar, controls panel,
  instruments panel with the engineering outputs of the last cycle, and an
  analysis panel with cylinder pressure and valve lift against crank angle,
  p-V diagram, flows, dyno curve, history, audio and performance plots.
  Panels can be resized and Tab cycles the layouts.
- Settings page (File > Settings, Ctrl+,) stored in `settings.ini`:
  fullscreen, vertical sync, interface scale and theme (dark, light or the
  engine theme's colors), units, master volume, muting in the background,
  simulation frequency and update checks.
- Engine designer: describe an engine by its parameters (layout, cylinder
  count, bore, stroke, rod length, compression ratio, cams, intake and
  exhaust, ignition curve, fuel, mixture, vehicle mass) and run it. Designs
  are saved as engine scripts and can be reopened in the designer.
- Tuning window to change the timing, rev limiter, mixture, combustion
  efficiency, wall temperature, heat transfer, friction, sound and
  simulation frequency of the running engine.
- Console window for script errors and messages; menus to pick engines and
  themes.

### Fixes
- Gauge needles swung around with the engine stopped: the needle spring was
  integrated explicitly and became unstable at low or uneven frame rates.
  Needles and smoothed values now use an exact, frame-rate independent
  response.
- A frame without simulation steps divided the intake flow rate by zero,
  sending the flow gauges to infinity.
- Status messages are no longer repeated every frame while an audio or
  simulation key is held.

## [0.2.0] - 2026-10-13

### Platforms and packaging
- Native Windows, Linux and macOS (Apple Silicon and Intel) versions. The
  Win32/Direct3D/DirectSound code paths were replaced by an SDL2 + OpenGL 4.1
  backend that is shared by all platforms.
- The ~800 MB of Windows-only Git submodules were replaced with trimmed,
  vendored copies of the dependencies; Boost, Flex and Bison are no longer
  needed to build.
- GitHub Actions build and test every push on Linux (GCC and Clang), macOS
  and Windows, validate every bundled engine script and smoke test the
  application.
- Pushing a version tag builds self-contained packages (Windows zip, Linux
  tar.gz, macOS universal app bundle) and publishes a GitHub release.
- Command line options (`--engine`, `--theme`, `--data`, `--fullscreen`,
  `--windowed`, `--version`); the data folder is found automatically and
  per-user files are stored in the platform's application data folder.

### Engineering physics model
- New `physics_model: "engineering"` engine setting (the original model
  remains the default): real air, eight species with NASA polynomial
  properties, enthalpy-carrying flows, metered lambda, a fuel library
  (gasoline, iso-octane, n-heptane, ethanol, methanol, E10, E85, methane,
  propane, hydrogen) with evaporative charge cooling, heat release from
  formation enthalpies with water-gas shift for rich mixtures, a
  quasi-dimensional entrainment flame with the laminar flame speed updated
  every step, Woschni heat transfer and Patton-Nitschke-Heywood or
  Chen-Flynn friction. See `docs/engineering.md`.
- Per-cycle engine metrics: gross/net IMEP, PMEP, BMEP, FMEP, mechanical,
  indicated and brake efficiency, ISFC/BSFC, volumetric efficiency, AFR and
  lambda, spark advance, CA10/50/90, peak pressure and temperature, wall
  heat loss.
- `engine-sim-dyno`: headless dynamometer sweep that writes the metrics as
  CSV, including SAE J1349 corrected torque and power. Included in the
  release packages.
- Engineering reference engine (`engines/engineering/audi_i5_engineering.mr`).
- Research notes, report and roadmap in `research/`.

### New features
- **In-app updates**: the application checks GitHub for new releases at
  startup; F8 downloads and installs the update and restarts. Disable with
  `--no-update-check`.
- **Rotary (Wankel) engines** with `wankel_engine`, `wankel_rotor`,
  `wankel_peripheral_port` and `add_rotor`, using the same script names as
  the official 0.1.14a release. Includes a two-rotor demo engine.
- **Drivetrain flex**: optional axle/tire compliance on the vehicle and
  clutch damper springs that slip past the clutch's torque limit
  (`simulate_flex`, `stiffness`, `damping`, `max_flex`, ...).
- **Brakes**: hold `.` to brake (`max_brake_force` on the vehicle).
- **Console** (F5) showing the loaded scripts and script errors.
- **Engine and theme switching** in the application with Page Up/Page Down
  and `[`/`]`; the selection is remembered between sessions.
- **Pause** with `P` (Right Arrow steps one frame while paused).
- Simulation quality settings available to scripts
  (`max_sle_solver_steps`, `fluid_simulation_steps`) as well as
  `heat_transfer_coefficient` and `block_temperature`.
- Script library compatibility with the Community Edition: `run()`,
  `k_32inH2O`, `celsius`, `constants.pi`, `engine_sim_theme.mr` for themes,
  and the vehicle inputs of newer versions are accepted.
- New metric theme; themes and engine scripts can be loaded directly.
- `engine-sim-script-check`: a headless tool that compiles scripts and runs
  each engine, used by CI (`--require-running`, `--trace`, `--crank`).

### Performance
- Exhaust impulse responses are convolved with partitioned FFT convolution
  (about 32 times faster for full-length responses).
- The audio synthesizer renders whole blocks and uses a fast per-instance
  random number generator.

### Fixes
- The legacy combustion consumed oxygen without fuel once the cylinder ran
  out of fuel.
- Random cycle variation used the C library's global generator; each
  cylinder now has its own seeded generator.
- Engines started out with their intake and cylinders full of inert gas;
  large engines (2JZ, Audi I5, 9-cylinder radial, Merlin V12 and others)
  failed to start with a normal crank. Every bundled engine now starts.
- Ignition events just before the end of the cycle were skipped when a
  simulation step crossed the wrap-around point.
- Memory leaks every time an engine was loaded (synthesizer buffers,
  filters, functions, camshafts, valvetrains, impulse responses, cylinder
  head and connecting rod arrays).
- Undefined behaviour in the vendored libraries (memory released through
  `void *`, mismatched `new`/`delete[]`, wrong `_aligned_malloc` argument
  order, missing virtual destructors).
- Data races between the simulation and audio threads.
- All exhaust channels shared the first channel's air noise filter.
- `RingBuffer::overwrite` used a member function instead of the start index.
- Gauge ranges were truncated to integers (e.g. 0-1.1 bar).
- Cylinder heat transfer could overshoot the wall temperature.
- Exhaust backflow was discarded instead of mixed into the exhaust system.
- Missing impulse response files crashed the application.
- Scripts that failed to compile or didn't create a vehicle/transmission
  crashed the application; reloading reused freed objects.
- Quick key taps were lost at low frame rates.
- Transmissions used the vehicle's script channel type.
- The Merlin V12's starter couldn't turn the engine over.

### Removed
- The original author's YouTube handle and logo from the info panel (the
  original author is credited in the README, the console and `--version`),
  and the original project's Patreon supporter list.
- The unused SDL2_image dependency, the Win32-only backends and demos of the
  vendored libraries, and an outdated duplicate of the part library
  (`assets/part-library`).
