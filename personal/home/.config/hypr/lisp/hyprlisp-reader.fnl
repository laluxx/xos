;; -*- mode: fennel; -*-
;; Package: hyprlisp-reader
;; Fennel compiler plugin: extend the # reader shorthand for key sequences.
;; parse-form is an unstable Fennel 1.6.1 hook; keep :versions in sync.
(local fennel (require "fennel"))

(local modifier-codes
       {:A "alt"
        :C "ctrl"
        :H "mod3"
        :M "alt"
        :S "shift"
        :s "super"})

(fn token-text [token]
  (if (= (type token) "string")
      token
      (if (and (= (type token) "table")
               (fennel.sym? token))
          (tostring token)
          nil)))

(fn parse-stroke [token]
  (local modifiers [])
  (var key token)
  (var reading-modifiers true)
  (while reading-modifiers
    (local code (string.sub key 1 1))
    (if (and (= (string.sub key 2 2) "-")
             (. modifier-codes code))
        (do
          (table.insert modifiers (. modifier-codes code))
          (set key (string.sub key 3)))
        (set reading-modifiers false)))
  (table.insert modifiers key)
  (fennel.sequence (unpack modifiers)))

(fn parse-form [form source _raw _stack]
  (when (and (fennel.list? form)
             (= (tostring (. form 1)) "hashfn")
             (fennel.sequence? (. form 2)))
    (local raw-strokes (. form 2))
    (local strokes [])
    (each [_ token (ipairs raw-strokes)]
      (local text (token-text token))
      (when text
        (table.insert strokes (parse-stroke text))))
    (when (= (# strokes) (# raw-strokes))
      (fennel.list
       (fennel.sym "hyprlisp-key-sequence" source)
       (fennel.sequence (unpack strokes))))))

{:name "hyprlisp key reader"
 :versions ["1.6.1"]
 :parse-form parse-form}
