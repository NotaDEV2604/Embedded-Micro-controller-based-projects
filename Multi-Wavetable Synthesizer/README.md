A simple electronic synth capable of generating polyphonic sine, saw, square, triangle notes. It also supports selections of multiple wavetables (eg, playing the saw and sine notes together).
The maximum number of notes that can be played simultaneously are 6.
The project is divided in two parts:
1) "synth_processor" handles the sound generation along with ADSR controls. Hardware consists of just a Arduino Uno, a speaker, and 4 potentiometers for controlling
  attack, decay, sustain, and release parameters of notes being played.
2) "synth_midi" consists of another Arduino and 13 push buttons. This program sends the commands of which notes are being played and which octave is selected to the synth_processor.
