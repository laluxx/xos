.DEFAULT_GOAL := run
PYTHON ?= python3
ARGS ?=
BUILDER ?= auto
PROFILE ?= pixel
PORT ?= 8080
export PYTHONDONTWRITEBYTECODE := 1
export XOS_BUILDER := $(BUILDER)
export XOS_PROFILE := $(PROFILE)

.PHONY: doctor run check test iso serve clean
doctor run check test clean:
	@$(PYTHON) -B -m xos $@ $(ARGS)

iso:
	@$(PYTHON) -B -m xos run --iso $(ARGS)

serve:
	@$(PYTHON) -B -m xos serve --port $(PORT) $(ARGS)
