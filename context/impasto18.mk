# Cycle 18: separate workshop lane; never activates live configuration.
PYTHON ?= python3
SOURCE ?= imports/hypr
.PHONY: impasto-hypr-test impasto-hypr-plan impasto-hypr-stage
impasto-hypr-test:
	@$(PYTHON) -B -m unittest discover -s context/impasto -p 'test_hypr_deploy.py' -v
impasto-hypr-plan:
	@$(PYTHON) -B context/impasto/hypr_deploy.py plan --source "$(SOURCE)" $(if $(PLUGIN),--plugin "$(PLUGIN)")
impasto-hypr-stage:
	@test -n "$(PLUGIN)" && test -n "$(OUTPUT)" || { printf '%s\n' 'Set PLUGIN to the exact realized Nix plugin path and OUTPUT to a new scratch directory.' >&2; exit 2; }
	@$(PYTHON) -B context/impasto/hypr_deploy.py stage --source "$(SOURCE)" --plugin "$(PLUGIN)" --output "$(OUTPUT)"
