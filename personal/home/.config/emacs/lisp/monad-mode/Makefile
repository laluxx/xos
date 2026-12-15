# Monad Mode Make interface.  Every public target is timed, logged and reported
# by the Python-stdlib runner.  Private __raw-* recipes contain the actual
# commands, so one suite can continue after failures without masking exit codes.
EMACS ?= emacs
EMACS_BATCH = $(EMACS) -Q --batch --eval '(setq load-prefer-newer t)' -L . -L test
PACKAGE_DIR ?= $(CURDIR)/.packages
PYTHON ?= python3
MAKE_UI = $(PYTHON) tools/make_ui.py
# Configurable child Make executable.  Do not reference $(MAKE) from Python
# wrapper recipes: GNU Make treats such recipes as recursive and executes
# them even during `make -n', falsely reporting checks that did not run.
MONAD_MAKE ?= make

# Recursive source inventory; no hand-maintained file list is needed.
ELISP = $(shell find . -type f -name '*.el' ! -path './.git/*' ! -path './.packages/*' \
               ! -path './test/*' ! -path './bench/*' | sort)

TASKS = test test-cycle02 test-cycle03 test-cycle04 test-cycle05 test-cycle06 test-cycle09 \
        test-tools verify-delta test-performance test-performance-strict \
        test-font-lock-regression benchmark-font-lock benchmark-font-lock-simple \
        benchmark-eldoc benchmark-matchers benchmark-semantic \
        benchmark-interaction benchmark-declarations benchmark-navigation benchmark-goal-overview \
        benchmark-status-info compile compile-strict doctor checkdoc \
        package-lint lint bootstrap clean clean-bytecode
BENCHMARKS = benchmark-font-lock benchmark-font-lock-simple benchmark-eldoc \
             benchmark-matchers benchmark-semantic benchmark-interaction \
             benchmark-declarations benchmark-navigation benchmark-status-info
DIAGNOSTICS = compile compile-strict test test-cycle02 test-cycle03 \
              test-cycle04 test-cycle05 test-cycle06 test-cycle09 test-performance \
              test-performance-strict test-font-lock-regression doctor \
              checkdoc package-lint test-tools $(BENCHMARKS)

.DEFAULT_GOAL := all
.PHONY: all check quickcheck triage failures dashboard history benchmark profile diagnostics diagnostics-bundle status trend bundle help clean-reports $(TASKS) \
        $(addprefix __raw-,$(TASKS))

# All public leaf targets use one consistent visual report.  Overrides such as
# EMACS=... or PACKAGE_DIR=... survive through GNU Make's recursive MAKEFLAGS.
$(TASKS):
	@$(MAKE_UI) run "$@" --make "$(MONAD_MAKE)"

# Suite orchestration continues after each failing target, then returns nonzero.
# A failed doctor cannot prevent test-tools from running (or vice versa).
all check:
	@$(MAKE_UI) suite "$@" compile-strict test test-performance doctor test-tools --make "$(MONAD_MAKE)"

# Fast enough to run during a single edit/compile/diagnose cycle.
quickcheck:
	@$(MAKE_UI) suite quickcheck compile-strict test-cycle09 test-performance doctor test-tools --make "$(MONAD_MAKE)"

# Use persisted reports to rerun only failing targets (no silent gate bypass).
triage:
	@$(MAKE_UI) triage --make "$(MONAD_MAKE)"

failures:
	@$(MAKE_UI) failures

dashboard:
	@$(MAKE_UI) dashboard

history:
	@$(MAKE_UI) history

benchmark:
	@$(MAKE_UI) suite benchmark $(BENCHMARKS) --make "$(MONAD_MAKE)"

profile:
	@MONAD_BENCH_CPU_PROFILE=1 $(MAKE_UI) suite profile $(BENCHMARKS) --make "$(MONAD_MAKE)"

diagnostics:
	@$(MAKE_UI) suite diagnostics $(DIAGNOSTICS) --make "$(MONAD_MAKE)"

# Collect a shareable archive even if diagnostics fails, preserving that exit.
diagnostics-bundle:
	@$(MONAD_MAKE) --no-print-directory diagnostics; outcome=$$?; \
	  $(MONAD_MAKE) --no-print-directory bundle; bundle_outcome=$$?; \
	  if test $$bundle_outcome -ne 0; then exit $$bundle_outcome; fi; \
	  exit $$outcome

help:
	@$(MAKE_UI) help

status:
	@$(MAKE_UI) status

trend:
	@$(MAKE_UI) trend

bundle:
	@$(MAKE_UI) bundle

clean-reports:
	@rm -rf .build/reports
	@printf 'Removed generated .build/reports/ history.\n'

# ---------- private recipes: never call directly from normal workflows -----
__raw-test:
	@$(EMACS_BATCH) -l test/batch-ert.el

__raw-test-cycle02:
	@MONAD_TEST_SELECTOR='^monad-cycle02-' $(EMACS_BATCH) -l test/batch-ert.el

__raw-test-cycle03:
	@MONAD_TEST_SELECTOR='^monad-cycle03-' $(EMACS_BATCH) -l test/batch-ert.el

__raw-test-cycle04:
	@MONAD_TEST_SELECTOR='^monad-cycle04-' $(EMACS_BATCH) -l test/batch-ert.el

__raw-test-cycle05:
	@MONAD_TEST_SELECTOR='^monad-cycle05-' $(EMACS_BATCH) -l test/batch-ert.el

__raw-test-cycle06:
	@MONAD_TEST_SELECTOR='^monad-cycle06-' $(EMACS_BATCH) -l test/batch-ert.el

__raw-test-cycle09:
	@MONAD_TEST_SELECTOR='^monad-cycle09-' $(EMACS_BATCH) -l test/batch-ert.el

__raw-test-tools:
	@$(PYTHON) -m unittest discover -s tools -p 'test_*.py' -v

__raw-verify-delta:
	@test -n "$(DELTA)" || (printf 'Specify DELTA=/path/to/cycle.tar.gz\n' >&2; exit 2)
	@$(PYTHON) tools/verify_delta.py "$(DELTA)" $(if $(BASELINE),--baseline "$(BASELINE)")

__raw-test-performance:
	@$(EMACS_BATCH) -l test/monad-mode-performance-test.el \
	  --eval '(ert-run-tests-batch-and-exit "^monad-performance-")'

__raw-test-performance-strict:
	@MONAD_PERF_STRICT=1 $(EMACS_BATCH) -l test/monad-mode-performance-test.el \
	  --eval '(ert-run-tests-batch-and-exit "^monad-performance-")'

__raw-test-font-lock-regression:
	@$(EMACS_BATCH) -l test/monad-mode-performance-test.el \
	  --eval '(ert-run-tests-batch-and-exit "^monad-performance-\\(simple-proof\\|specialized-matchers\\|feature-mask\\|no-asm-syntax\\)")'

__raw-benchmark-font-lock:
	@$(EMACS_BATCH) -l bench/font-lock-perf.el

__raw-benchmark-font-lock-simple:
	@$(EMACS_BATCH) -l bench/font-lock-simple-perf.el

__raw-benchmark-eldoc:
	@$(EMACS_BATCH) -l bench/eldoc-perf.el

__raw-benchmark-matchers:
	@$(EMACS_BATCH) -l bench/matcher-profile.el

__raw-benchmark-semantic:
	@$(EMACS_BATCH) -l bench/semantic-ranges.el

__raw-benchmark-interaction:
	@$(EMACS_BATCH) -l bench/interaction-perf.el

__raw-benchmark-declarations:
	@$(EMACS_BATCH) -l bench/declaration-index-perf.el

__raw-benchmark-navigation:
	@$(EMACS_BATCH) -l bench/navigation-perf.el

__raw-benchmark-goal-overview:
	@$(EMACS_BATCH) -l bench/goal-overview-perf.el

__raw-benchmark-status-info:
	@$(EMACS_BATCH) -l bench/status-info-perf.el

__raw-clean-bytecode:
	@find . -name '*.elc' ! -path './.packages/*' -delete

__raw-clean: __raw-clean-bytecode
	@rm -rf .packages

__raw-compile: __raw-clean-bytecode
	@$(EMACS_BATCH) -f batch-byte-compile $(ELISP)

__raw-compile-strict: __raw-clean-bytecode
	@$(EMACS_BATCH) --eval '(setq byte-compile-error-on-warn t)' \
	  -f batch-byte-compile $(ELISP)

__raw-doctor:
	@$(EMACS_BATCH) --eval '(require (quote package))' \
	  --eval '(setq package-user-dir "$(PACKAGE_DIR)")' \
	  --eval '(package-initialize)' -l test/batch-doctor.el

__raw-checkdoc:
	@MONAD_DOCTOR_CHECKS=checkdoc $(EMACS_BATCH) -l test/batch-doctor.el

__raw-package-lint:
	@MONAD_DOCTOR_CHECKS=package-lint $(EMACS_BATCH) \
	  --eval '(require (quote package))' \
	  --eval '(setq package-user-dir "$(PACKAGE_DIR)")' \
	  --eval '(package-initialize)' -l test/batch-doctor.el

__raw-lint: __raw-doctor

__raw-bootstrap:
	@$(EMACS_BATCH) --eval '(require (quote package))' \
	  --eval '(setq package-user-dir "$(PACKAGE_DIR)")' \
	  --eval '(add-to-list (quote package-archives) (quote ("melpa" . "https://melpa.org/packages/")) t)' \
	  --eval '(package-initialize)' \
	  --eval '(package-refresh-contents)' \
	  --eval '(dolist (pkg (quote (package-lint porg rainbow-delimiters))) (unless (package-installed-p pkg) (package-install pkg)))'
