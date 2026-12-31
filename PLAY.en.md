# Spore Continuum 0.2 · playing and testing stages

[Русский](PLAY.md)

**For the 0.2 test build on Steam Galactic Adventures 3.1.0.29.** This guide describes the controls in the source. Verification in GA is pending. The 0.1 prototype has different controls and only covers First camp.

## First launch

1. Keep Steam open and close Spore. In a prepared 0.2 installation, open **Spore-Continuum.exe** in the SporeContinuum folder. Avoid running individual files in play or .lab.
2. Select **Recommended** on the **Modules** tab. Double-click a module or press Space to toggle it. **Vehicle control** applies to Civilization. The **Space** module includes ship controls.
3. **Play** starts the Continuum campaign. If Windows has incorrect game paths, the button reads **Set up and play**. Changing paths also affects regular Spore. Settings lets you undo it.
4. Wait for the private profile to connect. Look for **Continuum    Private saves** in the galaxy. If connection fails or you see planets from the original profile, quit without saving.
5. Choose a planet and a stage. To unlock stages, enable **Early access to stages**. This uses a game command and the unlock can persist in that profile. Finish the introduction and unpause.

The stage card shows a short status by default. Click the title or press **F6** to expand or fold it. **F5** opens sections, species history in Creature or village affairs in Tribe. Panels can hide when you pause, enter an editor or switch away from the game.

## Quick start for tests

**A new test replaces the entire previous test copy.** The campaign stays separate. Capture a starting point first to keep a specific moment.

1. Choose a stage in **Quick start**. To use an existing save, choose **Continuum campaign** or **Last test**, select a world and click **Set starting point**. Each stage has its own point.
2. Without a save, choose **Prepare a new world**. Select a planet and stage in GA once, save and exit. In the manager, choose **Last test** and set the starting point.
3. Click **Start stage**. The manager creates a fresh copy. The game attempts to find a single matching world and checks its stage. GA still needs to start and load. Check **Test history** if entry fails.
4. **Ctrl+R** repeats the previous test with the same rules. Start a new test after changing the build or the starting point. **To campaign** restores the regular Play button.
5. For a single stage, leave **Selected stage and required components only** enabled. To test transitions, clear that option and enable both stages. **Legacy** carries history between consecutive stages. For a linked campaign as a created species, enable **Space** and **Creature**.

Intro skipping applies to early movies exposed by the engine. Tests can keep the graphics cache. Quick start opens a regular game window.

## Things to try

| Stage | First action |
|---|---|
| Cell | Check your energy, press **F7** to dart and watch the cooldown. |
| Creature | Select a nearby opponent, strike, dodge and try a grab. Compare the card in and out of combat. |
| Tribe | Select an adult by portrait or arrows. **F7** assigns wood gathering. **F8** starts a hunt. For a peaceful alternative, choose **Forage** under Jobs. |
| Civilization | Open **F5** and review city development and relations. Enable **Vehicle control** in the manager to drive a vehicle. |
| Space | Enter a solar system or fly above a planet. Press **F5**, choose **Ship**, then **Pilot**. Direct flight is unavailable on the galaxy map. |

### Creature combat

- **F7** starts a directional strike for 12 stamina. Keep the target in front and within reach until the wind-up ends.
- **F8** dodges for 18 stamina. Use **WASD** for direction. Spore still handles walking on land. A dodge moves the creature without guaranteeing immunity to damage.
- **F9** grabs an eligible target for 16 stamina. Press again to release. **Push away** becomes available during the hold.
- In water and flight, **W/S** control speed, **A/D** turn, **E/Q** change altitude and left/right arrows strafe.

### Controlling a villager

Take control of an idle adult with **F9**. Press **F7** once to mark a grove. Walk there with **WASD** or press **F7** again to approach. Wait for the load. Return to the food mat or press **F9** again to let the villager deliver the load. Stocks rise on delivery. The standard camera remains active.

For **First camp**, deliver 6 wood, collect 10 food, build an upgrade and trade or hold a feast. Press **?** for progress.

### Ship combat

| Controls | Action |
|---|---|
| W / S, A / D, E / Q | Move, turn, change altitude |
| F7 | Lock a hostile under the pointer or cycle available targets |
| Space | Fire at the locked target. Face the target to use the beam |
| F8 | Toggle the installed shield |
| F9 | Switch between the beam and missiles when both are installed |
| Shift with A or D | Dodge sideways with a drive and enough energy |
| R | Restore standard Spore controls |

The card shows the target, shield and weapon status. Check range, heading, energy and cooldown if a shot fails.

## Saves

Save through the Spore menu. Launch from Steam for the original game. Reopen the manager to continue a Continuum campaign.

- `profiles/Continuum` holds the campaign and creations. `profiles/Snapshots` holds backups. **Saves** can create a copy or restore the entire profile. The previous profile remains in a separate folder.
- `profiles/StartingPoints` holds the five starting points. `profiles/Practice` holds the last test. Saving during a test leaves its starting point untouched.
- Linked campaigns as a created species and artificial planet creation are restricted to test copies. Both still require verification in GA.
- If something goes wrong, start with **Settings → Verify files**. Keep the individual libraries out of the original installation. Use disposable saves for first tests.
