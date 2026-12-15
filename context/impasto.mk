# Additive workshop entry point. Run from the repository root.
PYTHON ?= python3
CONFIG_ROOT ?= $(if $(XDG_CONFIG_HOME),$(XDG_CONFIG_HOME),$(HOME)/.config)
.PHONY: impasto-source impasto-capture impasto-compare impasto-test
impasto-source:
	@$(PYTHON) -B context/impasto/fidelity.py source --root "$(CONFIG_ROOT)" $(if $(OUTPUT),--output "$(OUTPUT)")
impasto-capture:
	@$(PYTHON) -B context/impasto/fidelity.py capture --root "$(CONFIG_ROOT)" $(if $(OUTPUT),--output "$(OUTPUT)") $(if $(EMACS_SOCKET),--emacs-socket "$(EMACS_SOCKET)")
impasto-compare:
	@test -n "$(REFERENCE)" && test -n "$(CANDIDATE)" || { printf '%s\n' 'Set REFERENCE and CANDIDATE to snapshot files.' >&2; exit 2; }
	@$(PYTHON) -B context/impasto/fidelity.py compare "$(REFERENCE)" "$(CANDIDATE)" $(if $(OUTPUT),--output "$(OUTPUT)")
impasto-test:
	@$(PYTHON) -B -m unittest discover -s context/impasto -p 'test_fidelity.py' -v
