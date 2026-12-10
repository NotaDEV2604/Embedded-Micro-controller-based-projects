#include <MozziGuts.h>
#include <Oscil.h>
#include <tables/sin2048_int8.h>
#include <tables/saw2048_int8.h>
#include <tables/square_no_alias_2048_int8.h>
#include <tables/triangle2048_int8.h>
#include <EventDelay.h>
#include <ADSR.h>
#include <Wire.h>
#define SPEAKER_PIN 9
#define MAX_POLYPHONY 6
#define CONTROL_RATE 64

// Waveform selection switches
const int SIN_SWITCH = 2;
const int SAW_SWITCH = 3;
const int SQUARE_SWITCH = 4;
const int TRI_SWITCH = 5;

// ADSR Control Pins
const int ATTACK_PIN = A0;
const int DECAY_PIN = A1;
const int SUSTAIN_PIN = A2;
const int RELEASE_PIN = A3;

// Oscillators for different waveforms (one per voice)
Oscil<SIN2048_NUM_CELLS, AUDIO_RATE> sinOscils[MAX_POLYPHONY] = {
  Oscil<SIN2048_NUM_CELLS, AUDIO_RATE>(SIN2048_DATA),
  Oscil<SIN2048_NUM_CELLS, AUDIO_RATE>(SIN2048_DATA),
  Oscil<SIN2048_NUM_CELLS, AUDIO_RATE>(SIN2048_DATA),
  Oscil<SIN2048_NUM_CELLS, AUDIO_RATE>(SIN2048_DATA)
};

Oscil<SAW2048_NUM_CELLS, AUDIO_RATE> sawOscils[MAX_POLYPHONY] = {
  Oscil<SAW2048_NUM_CELLS, AUDIO_RATE>(SAW2048_DATA),
  Oscil<SAW2048_NUM_CELLS, AUDIO_RATE>(SAW2048_DATA),
  Oscil<SAW2048_NUM_CELLS, AUDIO_RATE>(SAW2048_DATA),
  Oscil<SAW2048_NUM_CELLS, AUDIO_RATE>(SAW2048_DATA)
};

Oscil<SQUARE_NO_ALIAS_2048_NUM_CELLS, AUDIO_RATE> squareOscils[MAX_POLYPHONY] = {
  Oscil<SQUARE_NO_ALIAS_2048_NUM_CELLS, AUDIO_RATE>(SQUARE_NO_ALIAS_2048_DATA),
  Oscil<SQUARE_NO_ALIAS_2048_NUM_CELLS, AUDIO_RATE>(SQUARE_NO_ALIAS_2048_DATA),
  Oscil<SQUARE_NO_ALIAS_2048_NUM_CELLS, AUDIO_RATE>(SQUARE_NO_ALIAS_2048_DATA),
  Oscil<SQUARE_NO_ALIAS_2048_NUM_CELLS, AUDIO_RATE>(SQUARE_NO_ALIAS_2048_DATA)
};

Oscil<TRIANGLE2048_NUM_CELLS, AUDIO_RATE> triangleOscils[MAX_POLYPHONY]= {
  Oscil<TRIANGLE2048_NUM_CELLS, AUDIO_RATE>(TRIANGLE2048_DATA),
  Oscil<TRIANGLE2048_NUM_CELLS, AUDIO_RATE>(TRIANGLE2048_DATA),
  Oscil<TRIANGLE2048_NUM_CELLS, AUDIO_RATE>(TRIANGLE2048_DATA),
  Oscil<TRIANGLE2048_NUM_CELLS, AUDIO_RATE>(TRIANGLE2048_DATA)
};

// Individual ADSR envelopes for each voice
ADSR<CONTROL_RATE, AUDIO_RATE> envelopes[MAX_POLYPHONY];

// Current frequencies
float currentFreqs[MAX_POLYPHONY] = {0};
int activeNoteCount = 0;

// Waveform mixing levels (0-255)
byte sinLevel = 127;
byte sawLevel = 127;
byte squareLevel = 127;
byte triangleLevel = 127;

void receiveNotes(int howMany);
int i;
bool noteActive[MAX_POLYPHONY] = {false};
void setup() {
  Serial.begin(115200);
  
  // Waveform switch setup
  pinMode(SIN_SWITCH, INPUT_PULLUP);
  pinMode(SAW_SWITCH, INPUT_PULLUP);
  pinMode(SQUARE_SWITCH, INPUT_PULLUP);
  pinMode(TRI_SWITCH, INPUT_PULLUP);
  pinMode(SPEAKER_PIN, OUTPUT);
  
  // I2C Slave Setup
  Wire.begin(8);  // Join I2C bus with address #8
  Wire.onReceive(receiveNotes);
  
  // Mozzi setup
  startMozzi(CONTROL_RATE);
  
  // Initialize envelopes
  for (int i = 0; i < MAX_POLYPHONY; i++) {
    envelopes[i].setAttackLevel(255);
    envelopes[i].setDecayLevel(200);
    envelopes[i].setSustainLevel(180);
    envelopes[i].setReleaseLevel(0);
    
    // Set initial ADSR times
    envelopes[i].setTimes(50, 200, 1000, 89); // attack, decay, sustain, release (ms)
  }
  
  Serial.println("Multi-waveform Polyphonic Synth Initialized");
}

void updateControl() {
  // Read ADSR values from analog pins
  int attackTime = map(analogRead(ATTACK_PIN), 0, 1023, 1, 1000);
  int decayTime = map(analogRead(DECAY_PIN), 0, 1023, 1, 1000);
  int sustainTime = 1000; // Fixed long sustain time
  int releaseTime = 89;
  int releaseLevel = map(analogRead(RELEASE_PIN), 0, 1023, 0, 2000);
  int sustainLevel = map(analogRead(SUSTAIN_PIN), 0, 1023, 0, 255);
  
  // Update waveform mixing flags based on switches
  sinLevel = (digitalRead(SIN_SWITCH) == LOW) ? 127 : 0;
  sawLevel = (digitalRead(SAW_SWITCH) == LOW) ? 127 : 0;
  squareLevel = (digitalRead(SQUARE_SWITCH) == LOW) ? 127 : 0;
  triangleLevel = (digitalRead(TRI_SWITCH) == LOW) ? 127 : 0;
  
  // Ensure at least one waveform is active
  if (sinLevel == 0 && sawLevel == 0 && squareLevel == 0 && triangleLevel == 0) {
    sinLevel = 127; // Default to sine if nothing selected
  }
  
  // Calculate the number of active waveforms for proper mixing
  byte activeWaveforms = (sinLevel > 0 ? 1 : 0) + (sawLevel > 0 ? 1 : 0) + (squareLevel > 0 ? 1 : 0) + (triangleLevel > 0 ? 1 : 0);
  
  // Adjust levels for consistent volume regardless of waveform count
  float scaleFactor = 1.0f / sqrt(activeWaveforms);
  sinLevel = sinLevel * scaleFactor;
  sawLevel = sawLevel * scaleFactor;
  squareLevel = squareLevel * scaleFactor;
  triangleLevel = triangleLevel * scaleFactor;
  
  // Update envelope parameters for all voices
  for (int i = 0; i < MAX_POLYPHONY; i++) {
    envelopes[i].setTimes(attackTime, decayTime, sustainTime, releaseTime);
    envelopes[i].setSustainLevel(sustainLevel);
    envelopes[i].setReleaseLevel(releaseLevel);
    
    // Only trigger envelopes for active notes
    if (i < activeNoteCount) 
    {
      
      // Update frequencies for all oscillators
      sinOscils[i].setFreq(currentFreqs[i]);
      sawOscils[i].setFreq(currentFreqs[i]);
      squareOscils[i].setFreq(currentFreqs[i]);
      triangleOscils[i].setFreq(currentFreqs[i]);
      
      // Trigger envelope if not already playing
      if (!noteActive[i])
      {
        envelopes[i].noteOn();
        noteActive[i] = true;
      }

      else if (noteActive[i]) 
      {
        envelopes[i].noteOff();
        noteActive[i] = false;
      } 

    }
    
    // Update envelope state
    envelopes[i].update();
  }

}

int updateAudio() {
  long totalOutput = 0;
  
  // Process each active voice
  for (int i = 0; i < MAX_POLYPHONY; i++) {
    if (noteActive[i] || envelopes[i].playing()){
      
      long voiceOutput = 0;

      // Mix all enabled waveforms for this voice
      if (sinLevel > 0) {
        voiceOutput += (sinOscils[i].next() * sinLevel) >> 8;
      }
      
      if (sawLevel > 0) {
        voiceOutput += (sawOscils[i].next() * sawLevel) >> 8;
      }
      
      if (squareLevel > 0) {
        voiceOutput += (squareOscils[i].next() * squareLevel) >> 8;
      }
      
      if (triangleLevel > 0) {
        voiceOutput += (triangleOscils[i].next() * triangleLevel) >> 8;
      }
      // Apply individual envelope
      voiceOutput = (envelopes[i].next() * voiceOutput) >> 8;
      
      // Add to total output
      totalOutput += voiceOutput;
    }
  }
  
  // Apply dynamic scaling based on active voices
  // Use square root scaling for more natural loudness
  int activeCount = max(1, activeNoteCount);
  totalOutput = (totalOutput * sqrt(4.0/activeCount)) / sqrt(4.0);
  
  // Constrain to prevent any potential clipping
  return constrain(totalOutput, -128, 127);
}

void receiveNotes(int howMany) {
  // First byte is the number of active notes
  if (Wire.available()) {
    activeNoteCount = Wire.read();
    activeNoteCount = constrain(activeNoteCount, 0, MAX_POLYPHONY);
    
    Serial.print("Active notes: ");
    Serial.println(activeNoteCount);
    
    // Read frequencies for each active note
    for (int i = 0; i < activeNoteCount; i++) {
      if (Wire.available() >= sizeof(float)) {
        Wire.readBytes((byte*)&currentFreqs[i], sizeof(float));
        
        Serial.print("Note ");
        Serial.print(i);
        Serial.print(": ");
        Serial.println(currentFreqs[i]);
      }
    }
  }
}

void loop() {
  audioHook();
}