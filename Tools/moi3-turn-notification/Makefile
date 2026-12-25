CFLAGS ?= -O2 -Wall -Wextra -Werror
SOFLAGS = -std=c11 -D_GNU_SOURCE -fPIC -shared -nostartfiles -Wl,-z,defs,-z,now,-z,relro

turn-notification.so: turn_notification.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SOFLAGS) -o $@ $<

# Run on the ARM64 release staging tree before generating its checksums.
# Keep the distribution's map registration script and its exit status intact.
.PHONY: stage test
stage: turn-notification.so
	@test -n "$(CLUSTER)" && test -f "$(CLUSTER)/boot-register.sh"
	@$(CC) -dumpmachine | grep -q '^aarch64.*linux-gnu'
	install -m 644 $< "$(CLUSTER)/"
	test -f "$(CLUSTER)/boot-register-map.sh" || mv "$(CLUSTER)/boot-register.sh" "$(CLUSTER)/boot-register-map.sh"
	install -m 755 boot-register.sh "$(CLUSTER)/"

test:
	@set -eu; tmp=$$(mktemp -d); trap 'rm -rf "$$tmp"' EXIT; \
	$(CC) $(CFLAGS) $(SOFLAGS) -DROOT=\"$$tmp\" turn_notification.c -o "$$tmp/filter.so"; \
	$(CC) $(CFLAGS) -DROOT=\"$$tmp\" test_turn_notification.c -o "$$tmp/check"; \
	mkdir -p "$$tmp/tmp" "$$tmp/vw/moi3-hmi-trial"; \
	LD_PRELOAD="$$tmp/filter.so" "$$tmp/check" unavailable; \
	mkdir -p "$$tmp/run/hmiplus-turn-notification"; \
	LD_PRELOAD="$$tmp/filter.so" "$$tmp/check"
