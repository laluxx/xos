;;; midi-mode.el --- Major mode for viewing and editing MIDI files -*- lexical-binding: t; -*-

;; Author: Laluxx
;; Version: 0.0.2
;; Package-Requires: ((emacs "27.1"))
;; Keywords: multimedia, midi, music
;; URL: https://github.com/laluxx/midi-mode

;; This file is not part of GNU Emacs.

;;
;; This program is free software; you can redistribute it and/or modify
;; it under the terms of the GNU General Public License as published by
;; the Free Software Foundation, either version 3 of the License, or
;; (at your option) any later version.
;;
;; This program is distributed in the hope that it will be useful,
;; but WITHOUT ANY WARRANTY; without even the implied warranty of
;; MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
;; GNU General Public License for more details.
;;
;; You should have received a copy of the GNU General Public License
;; along with this program.  If not, see <https://www.gnu.org/licenses/>.
;;

;;; Commentary:

;; `midi-mode' provides a human-readable major mode for MIDI files (.mid/.midi).
;;
;; Features:
;;   - Full MIDI 1.0 parser: note events, meta events, SysEx, running status
;;   - Per-track piano-roll visualisation with configurable width and fill char
;;   - Aligned event listing with GM instrument / drum names
;;   - Binary <-> decoded toggle (C-c C-c)
;;   - Round-trip save back to binary .mid
;;   - Soft nerd-icons integration for Dired
;;
;; Customisation:
;;   M-x customize-group RET midi RET
;;
;; Key bindings (decoded view):
;;   C-c C-c   Toggle binary / decoded view
;;   g         Reload from disk
;;   C-x C-s   Save back to .mid
;;   i         Show file statistics
;;   t         Jump to track N
;;   n / p     Next / previous event
;;   q         Quit window
;;   ?         Show key binding summary

;;; Code:

(require 'cl-lib)

;;;; Customisation Group

(defgroup midi nil
  "Major mode for viewing and editing MIDI files."
  :group 'multimedia
  :prefix "midi-")

(defcustom midi-viz-width t
  "Width of the piano-roll visualisation grid.

When t (the default) the grid fills the available window width
dynamically.  Re-rendering with `g' after resizing the window
will use the new width.

When a positive integer, that exact number of columns is used for
the grid regardless of window size.  Values of 80, 120, 200, etc.
are all valid; the buffer scrolls horizontally when lines exceed
the window (see `midi-truncate-lines')."
  :type '(choice (const   :tag "Dynamic (fit window)" t)
                 (integer :tag "Fixed column count"))
  :group 'midi)

(defcustom midi-viz-fill-char ?━
  "Character used to mark a note-on hit in the piano-roll grid.

Common choices:
  ?━  BOX DRAWINGS HEAVY HORIZONTAL  (default)
  ?█  FULL BLOCK
  ?■  BLACK SQUARE
  ?●  BLACK CIRCLE
  ?|  ASCII vertical bar"
  :type 'character
  :group 'midi)

(defcustom midi-viz-show-instrument-name t
  "If non-nil (default), show GM instrument/drum name as the lane label.
If nil, show the raw MIDI note name (e.g. \"A2\", \"C#4\") instead."
  :type 'boolean
  :group 'midi)

(defcustom midi-truncate-lines t
  "If non-nil (default), enable `truncate-lines' in `midi-mode' buffers.
This prevents long piano-roll rows from wrapping.
Set to nil if you prefer soft-wrapped lines."
  :type 'boolean
  :group 'midi)

;;;; MIDI Constants

(defconst midi-note-names
  ["C" "C#" "D" "D#" "E" "F" "F#" "G" "G#" "A" "A#" "B"]
  "Note names indexed by semitone (0 = C).")

(defconst midi-gm-instruments
  ["Acoustic Grand Piano" "Bright Acoustic Piano" "Electric Grand Piano"
   "Honky-tonk Piano" "Electric Piano 1" "Electric Piano 2" "Harpsichord"
   "Clavi" "Celesta" "Glockenspiel" "Music Box" "Vibraphone" "Marimba"
   "Xylophone" "Tubular Bells" "Dulcimer" "Drawbar Organ" "Percussive Organ"
   "Rock Organ" "Church Organ" "Reed Organ" "Accordion" "Harmonica"
   "Tango Accordion" "Acoustic Guitar (nylon)" "Acoustic Guitar (steel)"
   "Electric Guitar (jazz)" "Electric Guitar (clean)" "Electric Guitar (muted)"
   "Overdriven Guitar" "Distortion Guitar" "Guitar harmonics"
   "Acoustic Bass" "Electric Bass (finger)" "Electric Bass (pick)"
   "Fretless Bass" "Slap Bass 1" "Slap Bass 2" "Synth Bass 1" "Synth Bass 2"
   "Violin" "Viola" "Cello" "Contrabass" "Tremolo Strings"
   "Pizzicato Strings" "Orchestral Harp" "Timpani"
   "String Ensemble 1" "String Ensemble 2" "SynthStrings 1" "SynthStrings 2"
   "Choir Aahs" "Voice Oohs" "Synth Voice" "Orchestra Hit"
   "Trumpet" "Trombone" "Tuba" "Muted Trumpet" "French Horn"
   "Brass Section" "SynthBrass 1" "SynthBrass 2"
   "Soprano Sax" "Alto Sax" "Tenor Sax" "Baritone Sax"
   "Oboe" "English Horn" "Bassoon" "Clarinet"
   "Piccolo" "Flute" "Recorder" "Pan Flute" "Blown Bottle"
   "Shakuhachi" "Whistle" "Ocarina"
   "Lead 1 (square)" "Lead 2 (sawtooth)" "Lead 3 (calliope)"
   "Lead 4 (chiff)" "Lead 5 (charang)" "Lead 6 (voice)"
   "Lead 7 (fifths)" "Lead 8 (bass+lead)"
   "Pad 1 (new age)" "Pad 2 (warm)" "Pad 3 (polysynth)" "Pad 4 (choir)"
   "Pad 5 (bowed)" "Pad 6 (metallic)" "Pad 7 (halo)" "Pad 8 (sweep)"
   "FX 1 (rain)" "FX 2 (soundtrack)" "FX 3 (crystal)" "FX 4 (atmosphere)"
   "FX 5 (brightness)" "FX 6 (goblins)" "FX 7 (echoes)" "FX 8 (sci-fi)"
   "Sitar" "Banjo" "Shamisen" "Koto" "Kalimba" "Bag pipe"
   "Fiddle" "Shanai"
   "Tinkle Bell" "Agogo" "Steel Drums" "Woodblock" "Taiko Drum"
   "Melodic Tom" "Synth Drum" "Reverse Cymbal"
   "Guitar Fret Noise" "Breath Noise" "Seashore" "Bird Tweet"
   "Telephone Ring" "Helicopter" "Applause" "Gunshot"]
  "General MIDI instrument names for programs 0-127.")

(defconst midi-gm-drums
  '((35 . "Acoustic Bass Drum") (36 . "Bass Drum 1")    (37 . "Side Stick")
    (38 . "Acoustic Snare")     (39 . "Hand Clap")       (40 . "Electric Snare")
    (41 . "Low Floor Tom")      (42 . "Closed Hi Hat")   (43 . "High Floor Tom")
    (44 . "Pedal Hi-Hat")       (45 . "Low Tom")         (46 . "Open Hi-Hat")
    (47 . "Low-Mid Tom")        (48 . "Hi-Mid Tom")      (49 . "Crash Cymbal 1")
    (50 . "High Tom")           (51 . "Ride Cymbal 1")   (52 . "Chinese Cymbal")
    (53 . "Ride Bell")          (54 . "Tambourine")      (55 . "Splash Cymbal")
    (56 . "Cowbell")            (57 . "Crash Cymbal 2")  (58 . "Vibraslap")
    (59 . "Ride Cymbal 2")      (60 . "Hi Bongo")        (61 . "Low Bongo")
    (62 . "Mute Hi Conga")      (63 . "Open Hi Conga")   (64 . "Low Conga")
    (65 . "High Timbale")       (66 . "Low Timbale")     (67 . "High Agogo")
    (68 . "Low Agogo")          (69 . "Cabasa")          (70 . "Maracas")
    (71 . "Short Whistle")      (72 . "Long Whistle")    (73 . "Short Guiro")
    (74 . "Long Guiro")         (75 . "Claves")          (76 . "Hi Wood Block")
    (77 . "Low Wood Block")     (78 . "Mute Cuica")      (79 . "Open Cuica")
    (80 . "Mute Triangle")      (81 . "Open Triangle"))
  "General MIDI percussion map: (note . name) for channel 10.")

;;;; Data Structures

(cl-defstruct midi-file
  format        ; 0, 1, or 2
  num-tracks
  division      ; ticks per quarter-note (positive) or SMPTE (negative)
  tracks)       ; list of `midi-track'

(cl-defstruct midi-track
  events)       ; list of `midi-event'

(cl-defstruct midi-event
  delta-time    ; ticks since previous event
  type          ; keyword: :note-on :note-off :program-change etc.
  channel       ; integer 0-15, or nil for meta/sysex
  data)         ; plist of event-specific fields

;;;; Binary Parsing Helpers

(defun midi--read-bytes (buffer pos n)
  "Read N bytes big-endian from BUFFER at POS.  Return (value . new-pos)."
  (let ((val 0))
    (dotimes (i n)
      (setq val (logior (ash val 8) (aref buffer (+ pos i)))))
    (cons val (+ pos n))))

(defun midi--read-vlq (buffer pos)
  "Read a MIDI variable-length quantity from BUFFER at POS.
Return (value . new-pos)."
  (let ((result 0) (byte 0))
    (catch 'done
      (while t
        (setq byte   (aref buffer pos)
              pos    (1+ pos)
              result (logior (ash result 7) (logand byte #x7f)))
        (when (zerop (logand byte #x80))
          (throw 'done (cons result pos)))))))

;;;; MIDI Parser

(defun midi-parse-file (filename)
  "Parse the MIDI file at FILENAME.  Return a `midi-file' struct."
  (with-temp-buffer
    (set-buffer-multibyte nil)
    (insert-file-contents-literally filename)
    (midi--parse-buffer
     (vconcat (encode-coding-string (buffer-string) 'raw-text))
     0)))

(defun midi--parse-buffer (vec pos)
  "Parse a complete MIDI stream from byte vector VEC starting at POS."
  (unless (and (= (aref vec 0) ?M) (= (aref vec 1) ?T)
               (= (aref vec 2) ?h) (= (aref vec 3) ?d))
    (error "Not a valid MIDI file: missing MThd header"))
  (setq pos 4)
  (cl-destructuring-bind (hlen . p) (midi--read-bytes vec pos 4)
    (setq pos p)
    (unless (= hlen 6)
      (error "Unexpected MIDI header length %d (expected 6)" hlen)))
  (cl-destructuring-bind (fmt  . p) (midi--read-bytes vec pos 2) (setq pos p)
    (cl-destructuring-bind (ntrk . p) (midi--read-bytes vec pos 2) (setq pos p)
      (cl-destructuring-bind (div  . p) (midi--read-bytes vec pos 2) (setq pos p)
        (let ((tracks '()))
          (dotimes (_i ntrk)
            (cl-destructuring-bind (track . new-pos)
                (midi--parse-track vec pos)
              (push track tracks)
              (setq pos new-pos)))
          (make-midi-file :format fmt :num-tracks ntrk
                          :division div :tracks (nreverse tracks)))))))

(defun midi--parse-track (vec pos)
  "Parse one MTrk chunk from VEC at POS.  Return (midi-track . new-pos)."
  (unless (and (= (aref vec pos)       ?M) (= (aref vec (+ pos 1)) ?T)
               (= (aref vec (+ pos 2)) ?r) (= (aref vec (+ pos 3)) ?k))
    (error "Expected MTrk header at position %d" pos))
  (setq pos (+ pos 4))
  (cl-destructuring-bind (track-len . p) (midi--read-bytes vec pos 4)
    (setq pos p)
    (let ((end-pos (+ pos track-len))
          (events '())
          (running-status 0))
      (while (< pos end-pos)
        (cl-destructuring-bind (delta . p) (midi--read-vlq vec pos)
          (setq pos p)
          (let ((byte (aref vec pos)))
            (if (>= byte #x80)
                (setq running-status byte
                      pos (1+ pos))
              ;; running status: first data byte already at pos
              )
            (cl-destructuring-bind (event . new-pos)
                (midi--parse-event vec pos running-status delta)
              (push event events)
              (setq pos new-pos)))))
      (cons (make-midi-track :events (nreverse events)) end-pos))))

(defun midi--parse-event (vec pos status delta)
  "Parse one MIDI event from VEC at POS with STATUS byte and DELTA time."
  (let ((type    (logand status #xf0))
        (channel (logand status #x0f)))
    (cond
     ;; Meta event
     ((= status #xff)
      (let* ((meta-type (aref vec pos))
             (pos       (1+ pos)))
        (cl-destructuring-bind (meta-len . p) (midi--read-vlq vec pos)
          (cons (midi--make-meta-event delta meta-type
                                       (cl-subseq vec p (+ p meta-len)))
                (+ p meta-len)))))
     ;; SysEx
     ((= status #xf0)
      (cl-destructuring-bind (len . p) (midi--read-vlq vec pos)
        (cons (make-midi-event :delta-time delta :type :sysex :channel nil
                               :data (list :bytes (cl-subseq vec p (+ p len))))
              (+ p len))))
     ;; Note Off
     ((= type #x80)
      (cons (make-midi-event :delta-time delta :type :note-off :channel channel
                             :data (list :note     (aref vec pos)
                                         :velocity (aref vec (1+ pos))))
            (+ pos 2)))
     ;; Note On  (vel=0 => note-off per MIDI spec)
     ((= type #x90)
      (let ((note (aref vec pos)) (vel (aref vec (1+ pos))))
        (cons (make-midi-event :delta-time delta
                               :type (if (zerop vel) :note-off :note-on)
                               :channel channel
                               :data (list :note note :velocity vel))
              (+ pos 2))))
     ;; Polyphonic Aftertouch
     ((= type #xa0)
      (cons (make-midi-event :delta-time delta :type :aftertouch :channel channel
                             :data (list :note     (aref vec pos)
                                         :pressure (aref vec (1+ pos))))
            (+ pos 2)))
     ;; Control Change
     ((= type #xb0)
      (cons (make-midi-event :delta-time delta :type :control-change :channel channel
                             :data (list :controller (aref vec pos)
                                         :value      (aref vec (1+ pos))))
            (+ pos 2)))
     ;; Program Change
     ((= type #xc0)
      (cons (make-midi-event :delta-time delta :type :program-change :channel channel
                             :data (list :program (aref vec pos)))
            (+ pos 1)))
     ;; Channel Pressure (mono aftertouch)
     ((= type #xd0)
      (cons (make-midi-event :delta-time delta :type :channel-pressure :channel channel
                             :data (list :pressure (aref vec pos)))
            (+ pos 1)))
     ;; Pitch Bend  (centre = 8192)
     ((= type #xe0)
      (let* ((lsb  (aref vec pos))
             (msb  (aref vec (1+ pos)))
             (bend (- (logior (ash msb 7) lsb) 8192)))
        (cons (make-midi-event :delta-time delta :type :pitch-bend :channel channel
                               :data (list :value bend))
              (+ pos 2))))
     (t
      (cons (make-midi-event :delta-time delta :type :unknown :channel channel
                             :data (list :status status))
            pos)))))

(defun midi--make-meta-event (delta meta-type data)
  "Construct a `midi-event' for a meta event.
DELTA is the tick offset since the previous event.
META-TYPE is the raw meta-event type byte (e.g. #x51 for tempo).
DATA is the raw byte vector payload following the type and length."
  (let* ((type-sym
          (cl-case meta-type
            (#x00 :sequence-number)  (#x01 :text)
            (#x02 :copyright)        (#x03 :track-name)
            (#x04 :instrument-name)  (#x05 :lyric)
            (#x06 :marker)           (#x07 :cue-point)
            (#x20 :midi-channel-prefix)
            (#x2f :end-of-track)     (#x51 :set-tempo)
            (#x54 :smpte-offset)     (#x58 :time-signature)
            (#x59 :key-signature)    (#x7f :sequencer-specific)
            (t    :meta-unknown)))
         (parsed
          (cl-case meta-type
            ((#x01 #x02 #x03 #x04 #x05 #x06 #x07)
             (list :text (midi--bytes-to-string data)))
            (#x51
             (list :tempo (logior (ash (aref data 0) 16)
                                  (ash (aref data 1)  8)
                                  (aref data 2))))
            (#x58
             (list :numerator        (aref data 0)
                   :denominator      (expt 2 (aref data 1))
                   :clocks-per-click (aref data 2)
                   :notated-32nds    (aref data 3)))
            (#x59
             (list :sharps-flats (let ((b (aref data 0)))
                                   (if (> b 127) (- b 256) b))
                   :major-minor  (aref data 1)))
            (t (list :raw data)))))
    (make-midi-event :delta-time delta :type type-sym :channel nil :data parsed)))

(defun midi--bytes-to-string (bytes)
  "Convert byte vector BYTES to an Emacs string."
  (apply #'string (cl-coerce bytes 'list)))

;;;; Display Helpers

(defun midi-note-name (note)
  "Return the note name for MIDI NOTE 0-127, e.g. \"C4\", \"A#2\"."
  (format "%s%d"
          (aref midi-note-names (mod note 12))
          (1- (/ note 12))))

(defun midi-tempo-to-bpm (tempo)
  "Convert TEMPO (microseconds per beat) to beats per minute."
  (/ 60000000.0 tempo))

(defun midi--note-display-name (note is-drum)
  "Return a display string for NOTE on a drum or pitched channel.
NOTE is a MIDI note number 0-127.
IS-DRUM, if non-nil, indicates the note is on a percussion channel.
Respects `midi-viz-show-instrument-name'."
  (if (and is-drum midi-viz-show-instrument-name)
      (or (cdr (assq note midi-gm-drums)) (midi-note-name note))
    (midi-note-name note)))

(defun midi--max-note-name-width (track drum-channels)
  "Return the max display-name length of any note event in TRACK.
TRACK is a `midi-track' struct to scan.
DRUM-CHANNELS is a list of channel indices (0-based) treated as percussion."
  (let ((max-w 6))
    (dolist (event (midi-track-events track))
      (when (memq (midi-event-type event) '(:note-on :note-off))
        (let* ((ch      (midi-event-channel event))
               (is-drum (and ch (member ch drum-channels)))
               (note    (plist-get (midi-event-data event) :note))
               (w       (length (midi--note-display-name note is-drum))))
          (when (> w max-w) (setq max-w w)))))
    max-w))

(defun midi--key-name (sf)
  "Return the major key name for SF sharps/flats (-7 to 7)."
  (pcase sf
    ( 0 "C")  ( 1 "G")  (-1 "F")
    ( 2 "D")  (-2 "Bb") ( 3 "A")  (-3 "Eb")
    ( 4 "E")  (-4 "Ab") ( 5 "B")  (-5 "Db")
    ( 6 "F#") (-6 "Gb") ( 7 "C#") (-7 "Cb")
    (_ "?")))

(defun midi-format-event (event _programs drum-channels &optional name-width)
  "Return EVENT formatted as a human-readable string.
EVENT is a `midi-event' struct to format.
_PROGRAMS is accepted for API consistency but currently unused.
DRUM-CHANNELS is a list of channel indices (0-based) treated as percussion.
NAME-WIDTH optionally pads note names so velocity columns align across all
events."
  (let* ((delta   (midi-event-delta-time event))
         (type    (midi-event-type event))
         (ch      (midi-event-channel event))
         (data    (midi-event-data event))
         (is-drum (and ch (member ch drum-channels)))
         (nw      (or name-width 6))
         (nfmt    (format "+%%5d  Ch%%-2d  %%s  %%-%ds  vel=%%3d%%s" nw)))
    (cl-case type
      (:note-on
       (format nfmt delta (1+ ch) "NOTE-ON "
               (midi--note-display-name (plist-get data :note) is-drum)
               (plist-get data :velocity)
               (if is-drum " [DRUM]" "")))
      (:note-off
       (format nfmt delta (1+ ch) "NOTE-OFF"
               (midi--note-display-name (plist-get data :note) is-drum)
               (plist-get data :velocity)
               (if is-drum " [DRUM]" "")))
      (:program-change
       (let* ((prog (plist-get data :program))
              (name (if (< prog 128) (aref midi-gm-instruments prog) "?")))
         (format "+%5d  Ch%-2d  PROGRAM   %d (%s)" delta (1+ ch) (1+ prog) name)))
      (:control-change
       (format "+%5d  Ch%-2d  CC        controller=%d value=%d"
               delta (1+ ch) (plist-get data :controller) (plist-get data :value)))
      (:pitch-bend
       (format "+%5d  Ch%-2d  PITCH-BEND %+d" delta (1+ ch) (plist-get data :value)))
      (:channel-pressure
       (format "+%5d  Ch%-2d  PRESSURE  %d" delta (1+ ch) (plist-get data :pressure)))
      (:aftertouch
       (format "+%5d  Ch%-2d  AFTERTOUCH note=%s pressure=%d"
               delta (1+ ch)
               (midi-note-name (plist-get data :note))
               (plist-get data :pressure)))
      (:set-tempo
       (let ((tempo (plist-get data :tempo)))
         (format "+%5d  META  TEMPO     %d us/beat (%.1f BPM)"
                 delta tempo (midi-tempo-to-bpm tempo))))
      (:time-signature
       (format "+%5d  META  TIME-SIG  %d/%d  clocks=%d 32nds=%d"
               delta
               (plist-get data :numerator)     (plist-get data :denominator)
               (plist-get data :clocks-per-click) (plist-get data :notated-32nds)))
      (:key-signature
       (format "+%5d  META  KEY-SIG   %s %s"
               delta
               (midi--key-name (plist-get data :sharps-flats))
               (if (zerop (plist-get data :major-minor)) "major" "minor")))
      (:track-name
       (format "+%5d  META  TRACK     \"%s\"" delta (plist-get data :text)))
      (:instrument-name
       (format "+%5d  META  INSTR     \"%s\"" delta (plist-get data :text)))
      (:text
       (format "+%5d  META  TEXT      \"%s\"" delta (plist-get data :text)))
      (:copyright
       (format "+%5d  META  COPYRIGHT \"%s\"" delta (plist-get data :text)))
      (:lyric
       (format "+%5d  META  LYRIC     \"%s\"" delta (plist-get data :text)))
      (:marker
       (format "+%5d  META  MARKER    \"%s\"" delta (plist-get data :text)))
      (:end-of-track
       (format "+%5d  META  END-OF-TRACK" delta))
      (:sysex
       (format "+%5d  SYSEX %d bytes" delta (length (plist-get data :bytes))))
      (_ (format "+%5d  (%s)" delta type)))))

;;;; Piano-Roll Visualisation

(defun midi--viz-effective-width ()
  "Return the actual grid column count for this render pass.

When `midi-viz-width' is t: window width minus label/prefix space (min 40).
When `midi-viz-width' is an integer: use that value exactly."
  (if (integerp midi-viz-width)
      (max 1 midi-viz-width)
    (max 40 (- (window-width) 26))))

(defun midi--viz-collect-note-events (track)
  "Return a list of (abs-time note on?) for every note event in TRACK."
  (let ((abs 0) (result '()))
    (dolist (ev (midi-track-events track))
      (setq abs (+ abs (midi-event-delta-time ev)))
      (when (memq (midi-event-type ev) '(:note-on :note-off))
        (let* ((data (midi-event-data ev))
               (vel  (plist-get data :velocity))
               (on   (and (eq (midi-event-type ev) :note-on) (> vel 0))))
          (push (list abs (plist-get data :note) on) result))))
    (nreverse result)))

(defun midi--viz-build-hits (evs w max-t)
  "Return a hash (note . col) -> t for all note-on events in EVS.
W is the grid width; MAX-T is the total tick span of the track."
  (let ((hits (make-hash-table :test 'equal)))
    (dolist (ev evs)
      (when (nth 2 ev)
        (let* ((abs  (nth 0 ev))
               (note (nth 1 ev))
               (col  (min (1- w) (floor (* w (/ (float abs) max-t))))))
          (puthash (cons note col) t hits))))
    hits))

(defun midi--viz-make-row (w hits note fill)
  "Build a W-char string for NOTE using HITS.  Hits use FILL; empty = space.
W is the number of columns in the grid.
HITS is a hash table with (NOTE . COL) keys marking note-on positions.
NOTE is the MIDI note number 0-127 to render.
FILL is the character used to mark a hit position."  (let ((chars (make-vector w ?\s)))
    (dotimes (col w)
      (when (gethash (cons note col) hits)
        (aset chars col fill)))
    (apply #'string (append chars nil))))

(defun midi--viz-lane-label (note is-drum label-w)
  "Return a left-padded label of LABEL-W chars for NOTE.
When IS-DRUM and `midi-viz-show-instrument-name', use the GM drum name."
  (let ((name (if (and is-drum midi-viz-show-instrument-name)
                  (or (cdr (assq note midi-gm-drums)) (midi-note-name note))
                (midi-note-name note))))
    (format (format "%%-%ds" label-w) name)))

(defun midi--viz-render-drum (track)
  "Return a list of piano-roll row strings for a drum TRACK.
Only notes with at least one hit are rendered, highest note first."
  (let* ((evs    (midi--viz-collect-note-events track))
         (max-t  (or (and evs (cl-loop for e in evs maximize (car e))) 1))
         (w      (midi--viz-effective-width))
         (fill   midi-viz-fill-char)
         (hits   (midi--viz-build-hits evs w max-t))
         (notes  (cl-sort
                  (cl-remove-duplicates
                   (cl-loop for e in evs when (nth 2 e) collect (nth 1 e)))
                  #'>))
         (label-w
          (cl-loop for note in notes
                   maximize
                   (length (if midi-viz-show-instrument-name
                               (or (cdr (assq note midi-gm-drums))
                                   (midi-note-name note))
                             (midi-note-name note)))))
         (lines '()))
    (dolist (note notes)

    (push (format "│  %s  %s"
                  (midi--viz-lane-label note t label-w)
                  (midi--viz-make-row w hits note fill))
          lines))
    (nreverse lines)))

(defun midi--viz-render-pitched (track)
  "Return a list of piano-roll row strings for a pitched (non-drum) TRACK.
Rows with hits are always shown; C-note rows are shown for pitch orientation."
  (let* ((evs      (midi--viz-collect-note-events track))
         (hit-notes (cl-remove-duplicates
                     (cl-loop for e in evs when (nth 2 e) collect (nth 1 e))))
         (min-note (if hit-notes (apply #'min hit-notes) 60))
         (max-note (if hit-notes (apply #'max hit-notes) 72))
         (max-t    (or (and evs (cl-loop for e in evs maximize (car e))) 1))
         (w        (midi--viz-effective-width))
         (fill     midi-viz-fill-char)
         (hits     (midi--viz-build-hits evs w max-t))
         (label-w  4)
         (lines    '()))
    (cl-loop for note from max-note downto min-note do
             (let ((row (midi--viz-make-row w hits note fill)))
               (when (or (string-match-p (string fill) row)
                         (zerop (mod note 12)))
                 (push (format "│  %s  %s"
                               (midi--viz-lane-label note nil label-w)
                               row)
                       lines))))
    (nreverse lines)))

(defun midi--viz-insert-track (track drum-channels)
  "Insert the piano-roll visualisation for TRACK into the current buffer.
TRACK is a `midi-track' struct to render.
DRUM-CHANNELS is a list of channel indices (0-based) treated as percussion."
  (let* ((is-drum
          (cl-some (lambda (ev)
                     (and (midi-event-channel ev)
                          (member (midi-event-channel ev) drum-channels)
                          (memq (midi-event-type ev) '(:note-on :note-off))))
                   (midi-track-events track)))
         (lines (if is-drum
                    (midi--viz-render-drum  track)
                  (midi--viz-render-pitched track))))
    (when lines
      (insert "|\n")
      (dolist (line lines) (insert line "\n"))
      (insert "|\n"))))

;;;; Track Metadata

(defun midi--collect-channel-programs (track)
  "Return an alist (channel . program) for program-change events in TRACK."
  (let ((result '()))
    (dolist (ev (midi-track-events track))
      (when (eq (midi-event-type ev) :program-change)
        (push (cons (midi-event-channel ev)
                    (plist-get (midi-event-data ev) :program))
              result)))
    result))

(defun midi--find-drum-channels (_tracks)
  "Return the list of drum channel indices.
GM standard designates channel 10 (index 9) as percussion."
  '(9))

;;;; Buffer Rendering

(defun midi-render-to-buffer (midi-data)
  "Erase the current buffer and insert a human-readable view of MIDI-DATA."
  (let* ((fmt    (midi-file-format    midi-data))
         (ntrk   (midi-file-num-tracks midi-data))
         (div    (midi-file-division   midi-data))
         (tracks (midi-file-tracks     midi-data))
         (drum-channels (midi--find-drum-channels tracks))
         (inhibit-read-only t))
    (erase-buffer)
    (insert ";;; MIDI File\n")
    (insert (format ";;; Format:     %d (%s)\n"
                    fmt (pcase fmt
                          (0 "single track")
                          (1 "multi-track, synchronous")
                          (2 "multi-track, asynchronous")
                          (_ "unknown"))))
    (insert (format ";;; Tracks:     %d\n" ntrk))
    (insert (format ";;; Division:   %d ticks/quarter-note\n\n" div))
    (let ((track-num 0))
      (dolist (track tracks)
        (cl-incf track-num)
        (let* ((programs   (midi--collect-channel-programs track))
               (events     (midi-track-events track))
               (name-event (cl-find :track-name events :key #'midi-event-type))
               (track-name (when name-event
                             (plist-get (midi-event-data name-event) :text)))
               (name-width (midi--max-note-name-width track drum-channels)))
          (insert (format "┌─ Track %d%s\n"
                          track-num
                          (if track-name (format ": %s" track-name) "")))
          (midi--viz-insert-track track drum-channels)
          (dolist (event events)
            (insert "│ ")
            (insert (midi-format-event event programs drum-channels name-width))
            (insert "\n"))
          (insert (format "└─ End Track %d\n\n" track-num)))))))

;;;; Binary Writer

(defun midi--write-bytes (val n)
  "Encode VAL as N big-endian bytes; return a list."
  (let ((bytes '()))
    (dotimes (_i n)
      (push (logand val #xff) bytes)
      (setq val (ash val -8)))
    bytes))

(defun midi--write-vlq (val)
  "Encode VAL as a MIDI variable-length quantity; return a byte list."
  (if (zerop val)
      (list 0)
    (let ((bytes '()))
      (while (> val 0)
        (push (logand val #x7f) bytes)
        (setq val (ash val -7)))
      (cons (car bytes)
            (mapcar (lambda (b) (logior b #x80)) (cdr bytes))))))

(defun midi--event-to-bytes (event)
  "Serialise EVENT to a byte list (delta-time not included)."
  (let ((type (midi-event-type event))
        (ch   (midi-event-channel event))
        (data (midi-event-data event)))
    (cl-case type
      (:note-on
       (list (logior #x90 ch) (plist-get data :note) (plist-get data :velocity)))
      (:note-off
       (list (logior #x80 ch) (plist-get data :note) (plist-get data :velocity)))
      (:program-change
       (list (logior #xc0 ch) (plist-get data :program)))
      (:control-change
       (list (logior #xb0 ch) (plist-get data :controller) (plist-get data :value)))
      (:pitch-bend
       (let* ((v   (+ (plist-get data :value) 8192))
              (lsb (logand v #x7f))
              (msb (logand (ash v -7) #x7f)))
         (list (logior #xe0 ch) lsb msb)))
      (:channel-pressure
       (list (logior #xd0 ch) (plist-get data :pressure)))
      (:aftertouch
       (list (logior #xa0 ch) (plist-get data :note) (plist-get data :pressure)))
      (:set-tempo
       (let ((tempo (plist-get data :tempo)))
         (list #xff #x51 3
               (logand (ash tempo -16) #xff)
               (logand (ash tempo  -8) #xff)
               (logand tempo #xff))))
      (:time-signature
       (list #xff #x58 4
             (plist-get data :numerator)
             (round (log (plist-get data :denominator) 2))
             (plist-get data :clocks-per-click)
             (plist-get data :notated-32nds)))
      (:key-signature
       (let ((sf (plist-get data :sharps-flats)))
         (list #xff #x59 2 (if (< sf 0) (+ sf 256) sf) (plist-get data :major-minor))))
      (:end-of-track (list #xff #x2f 0))
      (:track-name
       (let ((b (string-to-list (plist-get data :text))))
         (append (list #xff #x03) (midi--write-vlq (length b)) b)))
      (:instrument-name
       (let ((b (string-to-list (plist-get data :text))))
         (append (list #xff #x04) (midi--write-vlq (length b)) b)))
      (:text
       (let ((b (string-to-list (plist-get data :text))))
         (append (list #xff #x01) (midi--write-vlq (length b)) b)))
      (:lyric
       (let ((b (string-to-list (plist-get data :text))))
         (append (list #xff #x05) (midi--write-vlq (length b)) b)))
      (:marker
       (let ((b (string-to-list (plist-get data :text))))
         (append (list #xff #x06) (midi--write-vlq (length b)) b)))
      (:sysex
       (let ((raw (plist-get data :bytes)))
         (append (list #xf0) (midi--write-vlq (length raw)) (cl-coerce raw 'list))))
      (_ (list)))))

(defun midi-serialize (midi-data)
  "Serialise MIDI-DATA (a `midi-file') to a unibyte binary string."
  (let* ((fmt    (midi-file-format    midi-data))
         (ntrk   (midi-file-num-tracks midi-data))
         (div    (midi-file-division   midi-data))
         (tracks (midi-file-tracks     midi-data))
         (all    (append (list ?M ?T ?h ?d)
                         (midi--write-bytes 6 4)
                         (midi--write-bytes fmt  2)
                         (midi--write-bytes ntrk 2)
                         (midi--write-bytes div  2))))
    (dolist (track tracks)
      (let ((tbytes '()))
        (dolist (ev (midi-track-events track))
          (setq tbytes (append tbytes
                               (midi--write-vlq (midi-event-delta-time ev))
                               (midi--event-to-bytes ev))))
        (setq all (append all
                          (list ?M ?T ?r ?k)
                          (midi--write-bytes (length tbytes) 4)
                          tbytes))))
    (apply #'unibyte-string all)))

;;;; Buffer-local State

(defvar-local midi--parsed-data nil
  "The `midi-file' struct for the current buffer.")

(defvar-local midi--source-file nil
  "Absolute path of the .mid/.midi file this buffer represents.")

(defvar-local midi--view-mode 'decoded
  "Current view mode: `decoded or `binary.")

;;;; Interactive Commands

(defun midi-revert ()
  "Re-parse and re-render the MIDI source file."
  (interactive)
  (unless midi--source-file
    (user-error "No source file associated with this buffer"))
  (setq midi--parsed-data (midi-parse-file midi--source-file))
  (let ((inhibit-read-only t))
    (midi-render-to-buffer midi--parsed-data))
  (goto-char (point-min))
  (set-buffer-modified-p nil)
  (message "Reloaded %s" (file-name-nondirectory midi--source-file)))

(defun midi-save ()
  "Write the parsed MIDI data back to the source .mid file."
  (interactive)
  (unless midi--parsed-data (user-error "No MIDI data to save"))
  (with-temp-file midi--source-file
    (set-buffer-multibyte nil)
    (insert (midi-serialize midi--parsed-data)))
  (set-buffer-modified-p nil)
  (message "Saved %s" (file-name-nondirectory midi--source-file)))

(defun midi-show-stats ()
  "Display a summary of the current MIDI file in the echo area."
  (interactive)
  (unless midi--parsed-data (user-error "No MIDI data loaded"))
  (let* ((tracks      (midi-file-tracks midi--parsed-data))
         (total-evs   (apply #'+ (mapcar (lambda (tr)
                                           (length (midi-track-events tr)))
                                         tracks)))
         (tempo-ev    (cl-loop for tr in tracks
                               for ev = (cl-find :set-tempo (midi-track-events tr)
                                                 :key #'midi-event-type)
                               when ev return ev)))
    (message "Format %d  |  %d track%s  |  %d tpq  |  %d events  |  %s"
             (midi-file-format     midi--parsed-data)
             (midi-file-num-tracks midi--parsed-data)
             (if (= 1 (midi-file-num-tracks midi--parsed-data)) "" "s")
             (midi-file-division   midi--parsed-data)
             total-evs
             (if tempo-ev
                 (format "%.1f BPM"
                         (midi-tempo-to-bpm
                          (plist-get (midi-event-data tempo-ev) :tempo)))
               "tempo unknown"))))

(defun midi-goto-track (n)
  "Move point to the start of track number N."
  (interactive "nGo to track: ")
  (goto-char (point-min))
  (unless (search-forward (format "Track %d" n) nil t)
    (user-error "Track %d not found" n)))

(defun midi-next-event ()
  "Move point to the next MIDI event line."
  (interactive)
  (forward-line 1)
  (while (and (not (eobp)) (not (looking-at "^│ +")))
    (forward-line 1)))

(defun midi-prev-event ()
  "Move point to the previous MIDI event line."
  (interactive)
  (forward-line -1)
  (while (and (not (bobp)) (not (looking-at "^│ +")))
    (forward-line -1)))

(defun midi-toggle-view ()
  "Toggle between the human-readable decoded view and the raw binary view.
In decoded view, events are listed with a piano-roll visualisation.
In binary view, the raw file bytes are shown as-is.
Use \\<midi-mode-map>\\[midi-toggle-view] to switch between views."
  (interactive)
  (unless midi--source-file
    (user-error "No source file associated with this buffer"))
  (let ((inhibit-read-only t))
    (if (eq midi--view-mode 'decoded)
        (progn
          (setq midi--view-mode 'binary)
          (erase-buffer)
          (set-buffer-multibyte nil)
          (insert-file-contents-literally midi--source-file)
          (goto-char (point-min))
          (message "Raw binary view  (C-c C-c to decode)"))
      (progn
        (setq midi--view-mode 'decoded)
        (erase-buffer)
        (set-buffer-multibyte t)
        (setq midi--parsed-data (midi-parse-file midi--source-file))
        (midi-render-to-buffer midi--parsed-data)
        (goto-char (point-min))
        (message "Decoded view  (C-c C-c for binary)")))))

;;;; Font-lock

(defvar midi-mode-font-lock-keywords
  ;; Box-drawing chars left in default face; only the text after is highlighted.
  `(("^;;; .*"                      . font-lock-comment-face)
    ("^┌─\\( Track.*\\)"            1 font-lock-keyword-face)
    ("^└─\\( End Track.*\\)"        1 font-lock-keyword-face)
    ;; Visualisation hit characters (covers the default ━ and popular alts)
    ("[━█■●|]+"                     . font-lock-function-name-face)
    ("NOTE-ON"                      . font-lock-function-name-face)
    ("NOTE-OFF"                     . font-lock-variable-name-face)
    ("PROGRAM"                      . font-lock-type-face)
    ("\\bMETA\\b"                   . font-lock-builtin-face)
    ("TEMPO\\|TIME-SIG\\|KEY-SIG"   . font-lock-preprocessor-face)
    ("\\[DRUM\\]"                   . font-lock-warning-face)
    ("SYSEX"                        . font-lock-constant-face)
    ("END-OF-TRACK"                 . font-lock-comment-face)
    ("vel=\\([0-9]+\\)"             1 font-lock-constant-face)
    ("Ch\\([0-9]+\\)"               1 font-lock-string-face)
    ("[A-G]#?-?[0-9]"               . font-lock-string-face))
  "Font-lock rules for `midi-mode'.")

;;;; Keymap

(defvar midi-mode-map
  (let ((map (make-sparse-keymap)))
    (define-key map (kbd "g")       #'midi-revert)
    (define-key map (kbd "C-x C-s") #'midi-save)
    (define-key map (kbd "C-c C-c") #'midi-toggle-view)
    (define-key map (kbd "i")       #'midi-show-stats)
    (define-key map (kbd "t")       #'midi-goto-track)
    (define-key map (kbd "n")       #'midi-next-event)
    (define-key map (kbd "p")       #'midi-prev-event)
    (define-key map (kbd "q")       #'quit-window)
    (define-key map (kbd "?")       #'midi-mode-help)
    map)
  "Keymap for `midi-mode'.")

(defun midi-mode-help ()
  "Display key binding summary in the echo area."
  (interactive)
  (message (concat "midi-mode: "
                   "C-c C-c toggle-view  g reload  C-x C-s save  "
                   "i stats  t goto-track  n/p next/prev  q quit  ? help")))

;;;; Mode Definition

;;;###autoload
(define-derived-mode midi-mode special-mode "MIDI"
  "Major mode for viewing and editing MIDI files (.mid / .midi).
The buffer shows a human-readable event listing preceded by a
per-track piano-roll visualisation.
\\{midi-mode-map}
Customise via \\[execute-extended-command] `customize-group' RET midi RET:
  `midi-viz-width'                t = dynamic width, integer = fixed columns
  `midi-viz-fill-char'            character for note hits (default: ━)
  `midi-viz-show-instrument-name' GM names vs. raw note names in viz
  `midi-truncate-lines'           prevent line wrapping (default: t)"
  (setq-local font-lock-defaults '(midi-mode-font-lock-keywords t))
  (font-lock-mode 1)
  (when midi-truncate-lines
    (setq-local truncate-lines t))
  (setq-local revert-buffer-function (lambda (&rest _) (midi-revert))))

;;;; File Opening

;;;###autoload
(defun midi-mode-open-file (file &optional dir)
  "Open FILE in a dedicated `midi-mode' buffer.
DIR, if provided, becomes the buffer's `default-directory' so that
\\[find-file] and other commands start in the right place."
  (let ((buf (get-buffer-create
              (format "*MIDI: %s*" (file-name-nondirectory file)))))
    (with-current-buffer buf
      (midi-mode)
      (setq default-directory  (or dir (file-name-directory (expand-file-name file)))
            midi--source-file  (expand-file-name file)
            midi--parsed-data  (midi-parse-file file))
      (let ((inhibit-read-only t))
        (midi-render-to-buffer midi--parsed-data))
      (goto-char (point-min))
      (set-buffer-modified-p nil))
    (switch-to-buffer buf)))

(defun midi--find-file-hook ()
  "Open .mid / .midi files automatically with `midi-mode-open-file'."
  (when (and buffer-file-name
             (string-match-p "\\.midi?\\'" buffer-file-name))
    ;; Capture both before killing — killing loses buffer-local vars
    ;; including default-directory.
    (let ((file buffer-file-name)
          (dir  default-directory))
      (kill-buffer (current-buffer))
      (midi-mode-open-file file dir))))

;;;###autoload
(add-hook 'find-file-hook #'midi--find-file-hook)

;;;###autoload
(add-to-list 'auto-mode-alist '("\\.midi?\\'" . fundamental-mode))

;;;; Nerd-Icons Integration

(defun midi--register-nerd-icon ()
  "Register the nf-md-midi nerd-icon for .mid and .midi files.
Safe to call even when nerd-icons is not installed."
  (when (and (boundp 'nerd-icons-extension-icon-alist)
             (fboundp 'nerd-icons-mdicon))
    (dolist (ext '("mid" "midi"))
      (setf (alist-get ext nerd-icons-extension-icon-alist nil nil #'equal)
            '(nerd-icons-mdicon "nf-md-midi" :face nerd-icons-blue)))))

(midi--register-nerd-icon)

(provide 'midi-mode)
;;; midi-mode.el ends here
