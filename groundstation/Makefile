PYTHON ?= python3
export PYTHONPATH := src

.PHONY: test run replay clean

test:
	$(PYTHON) -m unittest discover -s tests -v

run:
	$(PYTHON) -m depthstation

replay:
	$(PYTHON) -m depthstation --replay ../data/sample_mission.dslog

clean:
	rm -rf build dist src/*.egg-info
	find . -name __pycache__ -type d -exec rm -rf {} +
