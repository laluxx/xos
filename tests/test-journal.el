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
