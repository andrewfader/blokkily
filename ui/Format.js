.pragma library

// Text formatting shared by every panel.

// A number as two digits: step 3 prints as "03".
function fmt2(n) { return n.toString().padStart(2, "0") }

// A number as a producer types it: a decimal comma (a German number pad
// writes "-6,5") and a typographic minus are read as the point and the
// hyphen. Whatever follows the number ("dB") is ignored; NaN is no number.
function typedNumber(text) {
    return parseFloat(String(text).trim().replace("−", "-").replace(",", "."))
}

// A MIDI key as a note name with its octave: 60 prints as "C4".
function keyName(key) {
    var names = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
    return names[((key % 12) + 12) % 12] + (Math.floor(key / 12) - 1)
}
