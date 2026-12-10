# Monster Effects 0.37.0

Author: **jonasfelix92**. Target: **YFM Re-Decomp v0.3.0, API 12**.

- **586 Greenkappa:** when it enters face-up, destroys two random face-down Spells/Traps across both fields. There must be two targets.
- **591 Morphing Jar:** FLIP discards both real hands and each player draws up to five cards. If there are not enough, draws whatever is left, with no loss caused by the effect.
- **598 Little Chimera:** while face-up, FIRE gains 500 ATK and WATER loses 400 ATK.
- **602 Penguin Soldier:** FLIP returns up to two monsters; prioritizes the opponent and fills in from its own field. If the original owner's hand is full: sends it to the Graveyard.
- **609 Bladefly:** while face-up, WIND gains 500 ATK and EARTH loses 400 ATK.
- **610 Electric Lizard:** marks a non-Zombie attacker, preventing it from attacking on its next turn; shows a prohibition symbol.
- **616 Hourglass of Courage:** when it enters face-up or is revealed, including by an attack, halves its original ATK/DEF until the end of your next turn; then doubles the original values. Equipment and terrain stay independent.
- **628 Witch's Apprentice:** while face-up, DARK gains 500 ATK and LIGHT loses 400 ATK.
- **635 Queen's Double:** attacks directly by choosing an empty space on the opposing field.
- **641 Invader of the Throne:** FLIP exchanges control with a random opposing monster, if both are still on the field. Preserves the original owner for hand/Graveyard.
- **642 Mystical Sheep #1:** substitutes for one material in the weakest valid Fusion when it is the last monster in the queue; equipment may follow.

The auras reuse the hand power forecast, without repeated animations/sounds. FLIP and removals reuse the existing presentation and queue, including the v0.3.0 3D attack path. English descriptions adjusted.

When Dual Play is installed, use **0.5.9**, updated together with this installation: Morphing Jar also restores and discards the real cards temporarily hidden during the CPU's second play. This does not include future planning cards. The custom Hard Mode shared with Auto Duel was preserved.

**Reusable structures:** distinct targets, physical identity independent of the controller, control exchange in the existing queue, per-card deadlines, changes to original stats and discard/draw limited to the real hand. Findings and evidence are in the root `.md`, section 66.

Restart the game and start a new duel. The persistent state moved to version 9; old duel states were not migrated.

Windows i386 and Android ARM64 use the same sources and have their own objects. Controlled tests and prepared native Windows scenarios are evidence separate from a complete personal duel. ARM64 build and imports checked against the official APK; loading, controls and duels on an Android device are still pending.
