#include <Wire.h>

// Maximum number of simultaneous notes
#define MAX_POLYPHONY 6

// Note mapping from C3 to B4 with precise frequencies
const float NOTES[] = {
  523.25, 554.37, 587.33, 622.25, 659.26, 698.46,
  739.99, 783.99, 830.61, 880.00, 932.33, 987.77    // C4 to B4
};

// Buttons for note selection and octave control
const int NOTE_BUTTONS[] = {2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13}; // 8 buttons for notes
const int OCTAVE_UP_PIN = A0;
const int OCTAVE_DOWN_PIN = A1;

// Polyphony management
struct NoteEntry {
  float frequency;
  bool active;
};

NoteEntry activeNotes[MAX_POLYPHONY] = {0};
int currentOctave = 0;

void setup() {
  Wire.begin(); // Join I2C bus as master
  
  // Setup note selection buttons
  for (int i = 0; i < 14; i++) {
    pinMode(NOTE_BUTTONS[i], INPUT_PULLUP);
  }
  
  // Setup octave buttons
  pinMode(OCTAVE_UP_PIN, INPUT_PULLUP);
  pinMode(OCTAVE_DOWN_PIN, INPUT_PULLUP);
  
  // Attach interrupts for octave change
  attachInterrupt(digitalPinToInterrupt(OCTAVE_UP_PIN), changeOctaveUp, FALLING);
  attachInterrupt(digitalPinToInterrupt(OCTAVE_DOWN_PIN), changeOctaveDown, FALLING);
}

void loop() {
  // Clear previous active notes
  clearActiveNotes();
  
  // Check which notes are pressed
  for (int i = 0; i < 14; i++) {
    if (digitalRead(NOTE_BUTTONS[i]) == LOW) {
      addNote(NOTES[i] * pow(2, currentOctave));
    }
  }
  
  // Send active notes over I2C
  sendNotesToSynthesizer();
  
  // Small delay to prevent overwhelming the system
  delay(50);
}

void clearActiveNotes() {
  for (int i = 0; i < MAX_POLYPHONY; i++) {
    activeNotes[i].active = false;
  }
}

void addNote(float frequency) {
  // Try to find an empty slot
  for (int i = 0; i < MAX_POLYPHONY; i++) {
    if (!activeNotes[i].active) {
      activeNotes[i].frequency = frequency;
      activeNotes[i].active = true;
      return;
    }
  }
  // If no empty slot, replace the first note
}

void sendNotesToSynthesizer() {
  Wire.beginTransmission(8); // Transmit to device #8
  
  // Send number of active notes first
  int activeCount = 0;
  for (int i = 0; i < MAX_POLYPHONY; i++) {
    if (activeNotes[i].active) activeCount++;
  }
  Wire.write(activeCount);
  
  // Send frequencies of active notes
  for (int i = 0; i < MAX_POLYPHONY; i++) {
    if (activeNotes[i].active) {
      Wire.write((byte*)&activeNotes[i].frequency, sizeof(float));
    }
  }
  
  Wire.endTransmission();
}

void changeOctaveUp() {
  if (currentOctave < 1) {
    currentOctave++;
  }
}

void changeOctaveDown() {
  if (currentOctave > -1) {
    currentOctave--;
  }
}