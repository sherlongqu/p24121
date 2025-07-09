PYTHON ?= python3

.PHONY: all test algo fw gs integration sanitize sim run clean

all: test

test: algo fw gs

algo:
	$(MAKE) -C algorithms test

fw: algo
	$(MAKE) -C firmware test sim

gs:
	PYTHONPATH=groundstation/src $(PYTHON) -m unittest discover -s groundstation/tests -v

integration: fw
	PYTHONPATH=groundstation/src $(PYTHON) -m unittest groundstation.tests.test_integration -v

sanitize:
	$(MAKE) -C algorithms sanitize

sim:
	$(MAKE) -C firmware sim

run: sim
	$(MAKE) -C firmware run

clean:
	$(MAKE) -C algorithms clean
	$(MAKE) -C firmware clean
	$(MAKE) -C groundstation clean
