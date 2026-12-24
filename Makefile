.DEFAULT_GOAL := run
PYTHON ?= python3
ARGS ?=
BUILDER ?= auto
PROFILE ?= pixel
PORT ?= 8080
JOBS ?= auto
CORES ?= auto
NIX_JOBS ?= auto
VERBOSE ?= 1
COLOR ?= auto
SCOPE ?= full
export XOS_COLOR := $(COLOR)
MEMORY_PER_JOB_MIB ?= 1024
HEARTBEAT ?= 15
export XOS_MEMORY_PER_JOB_MIB := $(MEMORY_PER_JOB_MIB)
export XOS_HEARTBEAT_SECONDS := $(HEARTBEAT)
export XOS_JOBS := $(JOBS)
export XOS_CORES := $(CORES)
export XOS_NIX_JOBS := $(NIX_JOBS)
export XOS_VERBOSE := $(VERBOSE)
# Public workflows may mutate shared state; parallelize inside each workflow.
.NOTPARALLEL:
export PYTHONDONTWRITEBYTECODE := 1
export XOS_BUILDER := $(BUILDER)
export XOS_PROFILE := $(PROFILE)

.PHONY: doctor run check test iso stick serve clean validate
doctor run check test clean:
	@$(PYTHON) -B -m xos $@ $(ARGS)

iso:
	@$(PYTHON) -B -m xos run --iso $(ARGS)

# Writes the tested image to the last verified stick, or to STICK=usb-....
stick:
	@$(PYTHON) -B -m xos run --write-stick $(STICK) $(ARGS)

serve:
	@$(PYTHON) -B -m xos serve --port $(PORT) $(ARGS)

validate:
	@test -f context/validate-cycle-05.sh && test -f context/validation-cycle || { echo "XOS / release validation requires the full workshop checkout" >&2; exit 2; }
	@bash context/validate-cycle-05.sh "$$(cat context/validation-cycle)" "$(SCOPE)"
