;;; test-journal.el --- XOS editor regression -*- lexical-binding: t; -*-
(require 'ert)
(require 'xos-journal)
(ert-deftest xos-journal-decodes-real-schema ()
  (let ((rows (xos-journal-entries "{\"schema\":1,\"jobs\":[{\"label\":\"ISO\",\"log\":\"/tmp/iso.log\",\"wall_seconds\":1.25,\"exit_code\":0,\"output_bytes\":42}]}")))
    (should (equal (caar rows) "/tmp/iso.log"))
    (should (equal (substring-no-properties (aref (cadar rows) 0)) "DONE"))
    (should (equal (aref (cadar rows) 2) "1.250"))))
(ert-deftest xos-journal-rejects-unknown-schema ()
  (should-error (xos-journal-entries "{\"schema\":2,\"jobs\":[]}")))
(ert-deftest xos-journal-mode-has-entries-and-navigation ()
  (with-temp-buffer
    (xos-journal-mode)
    (should (eq (key-binding (kbd "RET")) #'xos-journal-open-log))))

(ert-deftest xos-install-journal-decodes-evidence ()
  (let ((rows (xos-install-journal-entries "{\"schema\":1,\"kind\":\"install-journal\",\"plans\":[{\"plan_id\":\"abc\",\"state\":\"blocked\",\"profile\":\"pixel\",\"target\":{\"path\":\"/dev/vda\"}}]}")))
    (should (equal (caar rows) "abc"))
    (should (equal (substring-no-properties (aref (cadar rows) 0)) "BLOCKED"))
    (should (equal (aref (cadar rows) 2) "/dev/vda"))))
(ert-deftest xos-install-journal-rejects-unknown-kind ()
  (should-error (xos-install-journal-entries "{\"schema\":1,\"kind\":\"other\",\"plans\":[]}")))

(ert-deftest xos-control-command-is-fixed-and-validated ()
  (should (equal (xos-control-command "quick" "pixel")
                 '("make" "--no-print-directory" "validate" "SCOPE=quick" "PROFILE=pixel" "COLOR=always" "VERBOSE=0")))
  (should-error (xos-control-command "full; rm" "pixel"))
  (should-error (xos-control-command "boot" "pixel;bad")))

(ert-deftest xos-control-dispatches-validation-asynchronously ()
  (require 'cl-lib)
  (let ((xos-control-profile "forge") seen)
    (cl-letf (((symbol-function 'compilation-start)
               (lambda (command &rest _) (setq seen command) (current-buffer))))
      (with-temp-buffer
        (xos-control-run "quick" default-directory)
        (should (equal seen (mapconcat #'shell-quote-argument
                                       (xos-control-command "quick" "forge") " ")))
        (should (memq #'ansi-color-compilation-filter compilation-filter-hook))))))

(ert-deftest xos-package-catalogue-entries ()
  (let ((rows (xos-package-entries "{\"schema\":1,\"kind\":\"declared-package-catalogue\",\"profile\":\"pixel\",\"packages\":[{\"nix\":\"git\",\"profiles\":[\"core\",\"pixel\"],\"roles\":{\"core\":\"Version control\",\"pixel\":\"Version control\"},\"selected\":true}]}")))
    (should (equal (caar rows) "git"))
    (should (equal (substring-no-properties (aref (cadar rows) 0)) "ROOT"))
    (should (equal (aref (cadar rows) 2) "Version control")))
  (should-error (xos-package-entries "{\"schema\":2}")))

(ert-deftest xos-control-performance-actions ()
  (should (member "ARGS=--build-timings" (xos-control-command "timings" "pixel")))
  (should (member "ARGS=--benchmark-plan 5" (xos-control-command "benchmark" "core"))))

(ert-deftest xos-control-service-actions ()
  (should (member "ARGS=--service-status" (xos-control-command "services" "pixel")))
  (should (member "ARGS=--service-plan" (xos-control-command "service plan" "core"))))

(ert-deftest xos-control-recipe-actions ()
  (should (member "ARGS=--recipe-plan minimal" (xos-control-command "recipe minimal" "pixel")))
  (should (member "ARGS=--recipe-plan details" (xos-control-command "recipe details" "core"))))

(ert-deftest xos-control-source-inputs-action ()
  (should (member "ARGS=--source-inputs" (xos-control-command "source inputs" "core"))))
