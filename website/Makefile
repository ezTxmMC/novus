# The documentation site. novusc compiles .nvmd pages directly via nvh-markdown (no pre-generation needed).
#
#   make deps       fetch the dependencies (nvh-markdown, nvh-tailwindcss)
#   make sync       refresh snapshot/ from a Novus checkout (NOVUS=path); only needed to update the numbers and examples
#   make dev        dev server on :8080 (Tailwind watches)
#   make export     static site in dist/ + link check
#   make content    optional: materialize content/**/*.nvmd -> *.nvh via nvh-markdown's generator
#   make clean      removes dist/ and any generated .nvh files
NOVUSC ?= novusc
DEPS ?= $(or $(NOVUS_DEPS),$(HOME)/.novus/deps)
NVMD ?= $(DEPS)/github.com/ezTxmMC/nvh-markdown@latest/nvmd.nv
DIST ?= dist

.PHONY: deps sync content dev export clean

# fetches nvh-markdown and nvh-tailwindcss (project.nv) into the dependency cache
deps:
	$(NOVUSC) deps

# refreshes snapshot/ from a Novus checkout: make sync NOVUS=../novus
sync:
	tools/sync.sh $(NOVUS)

content: deps
	$(NOVUSC) run $(NVMD) build content

dev: deps
	$(NOVUSC) run main.nv

export: deps
	$(NOVUSC) run main.nv export $(DIST)
	$(NOVUSC) run tools/linkcheck.nv $(DIST)

clean:
	$(NOVUSC) run $(NVMD) clean content
	rm -rf $(DIST)
