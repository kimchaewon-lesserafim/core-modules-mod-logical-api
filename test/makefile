PKG_CONFIG_LIBDIR := /usr/lib/pkgconfig:/lib/pkgconfig:/usr/lib/x86_64-linux-gnu/pkgconfig:$(PKG_CONFIG_LIBDIR)
MACHINE = $(shell $(CC) -dumpmachine)
SUBDIRS := $(wildcard mod_logical-api*)
OBJDIR = ../output/$(MACHINE)/coverage
MODDIRS := $(wildcard common/dummy-*)
COVERREPORT = report

export OBJDIR

run: $(OBJDIR)/ | mod-logical-api
	@for dir in $(MODDIRS); do make -C $$dir || exit -1; done
	@for dir in $(SUBDIRS); do make -C $$dir $@  || exit -1; done
	@rm -rf $(OBJDIR)/test* $(OBJDIR)/dummy* $(OBJDIR)/common* $(OBJDIR)/mock*
	@rm -rf $(MOT_DIR)

clean:
	rm -rf $(OBJDIR)
	rm -rf $(OBJDIR)/$(COVERREPORT)
	@for dir in $(MODDIRS); do make -C $$dir clean || exit -1; done
	find .. -name "run_test" -delete

coverage: $(OBJDIR)/$(COVERREPORT)/
	@cd $(OBJDIR) && ln -sf ../../../src/logical_api_validate.c logical_api_validate.c
	@cd $(OBJDIR) && ln -sf ../../../src/logical_api_utils.c logical_api_utils.c
	@cd $(OBJDIR) && ln -sf ../../../src/logical_api_mutators.c logical_api_mutators.c
	@cd $(OBJDIR) && ln -sf ../../../src/logical_api_main.c logical_api_main.c
	@cd $(OBJDIR) && ln -sf ../../../src/logical_api_getters.c logical_api_getters.c
	@cd $(OBJDIR) && ln -sf ../../../src/logical_api_dns.c logical_api_dns.c
	@cd $(OBJDIR) && ln -sf ../../../src/logical_api_component.c logical_api_component.c
	@mkdir -p $(OBJDIR)/wan && cd $(OBJDIR)/wan && ln -sf ../../../../src/wan/logical_api_wan.c logical_api_wan.c
	@mkdir -p $(OBJDIR)/subnet && cd $(OBJDIR)/subnet && ln -sf ../../../../src/subnet/logical_api_subnet.c logical_api_subnet.c
	@mkdir -p $(OBJDIR)/lan && cd $(OBJDIR)/lan && ln -sf ../../../../src/lan/logical_api_lan.c logical_api_lan.c
	@cd $(OBJDIR)/lan && ln -sf ../../../../src/lan/logical_api_hostname.c logical_api_hostname.c
	@cd $(OBJDIR) && \
	for i in $$(find . -type f -iname "*.o"); do \
		gcov -c -b -f --long-file-names --preserve-paths $$i > /dev/null; \
	done
	@cd $(OBJDIR) && for i in $$(find . -name "*.h.gcov"); do rm $$i > /dev/null; done
	cd $(OBJDIR) && gcovr -k -p -r ../../.. -s -g --html --html-details -o ./$(COVERREPORT)/index.html
	cd $(OBJDIR) && gcovr -k -p -r ../../.. -s -g | tee ./$(COVERREPORT)/gcovr_summary.txt

$(OBJDIR)/:
	mkdir -p $@

$(OBJDIR)/$(COVERREPORT)/:
	mkdir -p $@

mod-logical-api:
	make -C ../src all UNIT_TEST=y

.PHONY: run clean coverage
