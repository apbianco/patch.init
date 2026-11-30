# Top-level Makefile for patch.init projects

PROJECTS = CV CVRecorder GCCA Gate Knobs Switches ToggleSwitch TuringMachine VSTrig

.PHONY: all clean $(PROJECTS)

all: $(PROJECTS)

$(PROJECTS):
	$(MAKE) -C $@

clean:
	for dir in $(PROJECTS); do \
		$(MAKE) -C $$dir clean; \
	done
