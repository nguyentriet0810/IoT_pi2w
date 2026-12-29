# SPDX-License-Identifier: MIT
.DEFAULT_GOAL := help
JOBS ?= 4
TOOLS := build/dev-tools/bin
SOURCES := apps libs tests

.PHONY: help setup doctor build debug release test sanitize coverage format format-check lint check clean hooks

help:
	@echo 'make unit | integration | system   Run one CTest suite'
	@echo 'make version                      Validate VERSION and CHANGELOG.md'
	@echo 'make firmware-package | firmware-verify   Check annotated tag and production artifacts'
	@echo 'make setup          Check host dependencies and install local quality tools'
	@echo 'make doctor         Check host dependencies and configure debug'
	@echo 'make build | test   Build debug binaries or build and run CTest'
	@echo 'make release        Optimized host build without test-only paths'
	@echo 'make sanitize       Run CTest with ASan and UBSan'
	@echo 'make coverage       Generate build/host-coverage/report/index.html'
	@echo 'make format         Rewrite C/C++ sources with clang-format'
	@echo 'make format-check   Check formatting without rewriting files'
	@echo 'make lint           Analyze compilation units with clang-tidy'
	@echo 'make check          Run format-check, lint and test'
	@echo 'make hooks          Install optional pre-commit hook'
	@echo 'make clean          Clean debug build outputs only'

doctor:
	@for tool in cmake ninja c++ python3 openssl dtc fdtget fdtoverlay; do \
		command -v $$tool >/dev/null || { echo "Missing $$tool. See docs/development/host.md"; exit 1; }; \
	done
	cmake --preset host-debug

setup: doctor
	python3 -m venv build/dev-tools
	$(TOOLS)/python -m pip install -r tools/build/requirements.txt

build debug: doctor
	cmake --build --preset host-debug --parallel $(JOBS)

test: build
	ctest --preset host-debug --output-junit "$(CURDIR)/build/host-debug/tests.xml"

release:
	cmake --preset host-release
	cmake --build --preset host-release --parallel $(JOBS)

sanitize:
	cmake --preset host-sanitize
	cmake --build --preset host-sanitize --parallel $(JOBS)
	ctest --preset host-sanitize --output-junit "$(CURDIR)/build/host-sanitize/tests.xml"

coverage:
	cmake --preset host-coverage
	# Moved sources leave stale gcov notes outside Ninja's current target graph.
	find build/host-coverage -type f \( -name '*.gcda' -o -name '*.gcno' \) -delete
	cmake --build --preset host-coverage --clean-first --parallel $(JOBS)
	ctest --preset host-coverage --output-junit "$(CURDIR)/build/host-coverage/tests.xml"
	mkdir -p build/host-coverage/report
	$(TOOLS)/gcovr --root . --filter apps/ --filter libs/ --print-summary \
		--html-details build/host-coverage/report/index.html build/host-coverage

format format-check:
	find $(SOURCES) -type f \( -name '*.cpp' -o -name '*.hpp' -o -name '*.c' -o -name '*.h' \) \
		-exec $(TOOLS)/clang-format $(if $(filter format,$@),-i,--dry-run --Werror) {} +

lint:
	cmake --preset host-lint
	find $(SOURCES) -type f \( -name '*.cpp' -o -name '*.c' \) -print0 | \
		xargs -0 -r -P $(JOBS) -n 1 $(TOOLS)/clang-tidy -quiet -p build/host-lint

check: format-check lint test

hooks:
	$(TOOLS)/pre-commit install

clean:
	cmake --build --preset host-debug --target clean

.PHONY: unit integration system version firmware-package firmware-verify
unit integration system: build
	ctest --preset host-debug -L "^$@$$"

version:
	python3 tools/release/firmware.py check

firmware-package firmware-verify:
	python3 tools/release/firmware.py $(patsubst firmware-%,%,$@) --tag "v$$(cat VERSION)"
