EMACS ?= emacs
BATCH = $(EMACS) -Q --batch -L .
FILES = witness-core.el witness-index.el witness-consult.el witness-org.el witness.el

.PHONY: test test-one compile checkdoc package-lint install-package-lint check clean clean-build clean-cache

XDG_CONFIG_HOME ?= $(HOME)/.config
WITNESS_CACHE_FILE ?= $(XDG_CONFIG_HOME)/emacs/witness/index.el
WITNESS_PACKAGE = witness
LEGACY_WITNESS_CACHE_DIR = file-$(WITNESS_PACKAGE)

test:
	@./test/test-runner-format.sh
	@./test/run-tests.sh "$(EMACS)"

test-one:
	@test -n "$(TEST)" || { echo "Usage: make test-one TEST=witness-test-name"; exit 2; }
	@WITNESS_TEST_SELECTOR="$(TEST)" ./test/run-tests.sh "$(EMACS)"

compile:
	$(BATCH) -f batch-byte-compile $(FILES)

checkdoc:
	$(BATCH) --eval "(progn (require 'checkdoc) (dolist (f '(\"witness-core.el\" \"witness-index.el\" \"witness-consult.el\" \"witness-org.el\" \"witness.el\")) (find-file f) (checkdoc-current-buffer t)))"

install-package-lint:
	$(EMACS) -Q --batch --eval "(progn (require 'package) (add-to-list 'package-archives '(\"melpa\" . \"https://melpa.org/packages/\") t) (package-initialize) (package-refresh-contents) (package-install 'package-lint))"

package-lint:
	$(BATCH) --eval "(progn (require 'package-lint) (dolist (f '(\"witness-core.el\" \"witness-index.el\" \"witness-consult.el\" \"witness-org.el\" \"witness.el\")) (find-file f) (setq-local package-lint-main-file \"witness.el\") (package-lint-buffer)))"

check: clean compile test checkdoc

clean: clean-build clean-cache

clean-build:
	rm -f *.elc test/*.elc

clean-cache:
	@rm -f "$(WITNESS_CACHE_FILE)" "$(HOME)/.emacs.d/witness/index.el" \
	       "$(XDG_CONFIG_HOME)/emacs/$(LEGACY_WITNESS_CACHE_DIR)/index.el" \
	       "$(HOME)/.emacs.d/$(LEGACY_WITNESS_CACHE_DIR)/index.el"
	@printf '%s\n' "Cleared derived Witness central cache (sidecars preserved)"
