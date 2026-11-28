OUTCOLD 808 CLEAR - make your 808 and bass hit harder (VST3 for Reason, Mac)
======================================================================

ONE PLUGIN, THREE ROLES. Put a copy on each track and pick its ROLE (top right).

  BASS role   - on your bass. Sidechain = your 808.
                Finds the 808's note and cuts exactly that frequency (and its
                2nd harmonic) out of the bass, only while the 808 hits.

  808 role    - on your 808. Sidechain = your kick.
                * Ducks the 808 for a split second when the kick lands, so both punch.
                * Saturation adds harmonics so the 808 is heard on phones and earbuds
                  (level is matched automatically, so it won't just get louder).
                * Shows the 808's note and tells you if it's out of tune or out of key.

  OTHER role  - on pads, vocals, synths, FX. No sidechain needed.
                A steep low cut that clears room for the 808 and bass.

  EVERY role  - "Mono lows below" folds everything under ~120 Hz to mono so
                the low end stays tight on club systems.
              - Pick your song's key and scale to check the 808 is in key.

BUILD IT (one time)
1. Unzip this folder somewhere, like your Desktop.
2. Open Terminal (Cmd+Space, type Terminal).
3. Type:  bash   (with a space after it), drag build.sh into the window, press Enter.
4. Wait a few minutes. It installs itself into ~/Library/Audio/Plug-Ins/VST3.
   If it asks to install Apple's developer tools, say yes, then run step 3 again.

USE IT IN REASON
1. Restart Reason. Add "OutCold 808 Clear" as an effect on a track and pick its Role.
2. Press Tab to flip the rack around.
3. Bass role: cable your 808 into OutCold 808 Clear's "Sidechain In" on the back.
   808 role:  cable your kick into it instead.
   (Use a Spider Audio Merger & Splitter to split a signal if it's already used.)
4. Play the beat and watch the screen.

KNOBS
Clear Amount  - how deep the bass gets cut under the 808 (6-12 dB is a good range)
Sensitivity   - how loud the sidechain must be before anything happens.
                If the meter barely moves, turn this down.
Focus         - higher = narrower, more surgical cut
Attack        - how fast it reacts when the 808 / kick hits
Release       - how fast the bass comes back after the 808
Manual Freq   - fixed frequency to cut when Mode is set to Manual
Duck Amount   - how far the 808 dips when the kick hits (4-8 dB is typical)
Duck Release  - how fast the 808 comes back after the kick (60-150 ms)
Saturation    - grit and harmonics on the 808
Low Cut       - everything below this is removed (Other role)
