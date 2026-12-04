KDIR ?= /lib/modules/$(shell uname -r)/build
MODULE_DIR := $(CURDIR)

.PHONY: all clean user-tools

all:
	$(MAKE) -C $(KDIR) M=$(MODULE_DIR) modules

clean:
	$(MAKE) -C $(KDIR) M=$(MODULE_DIR) clean
	$(RM) -r build

user-tools:
	mkdir -p build
	$(CC) -std=c11 -Wall -Wextra -Wpedantic -Iinclude -I../Shared/include \
		tools/blacksharp-hw-test.c -o build/blacksharp-hw-test
	$(CC) -std=c11 -Wall -Wextra -Wpedantic -Iinclude -I../Shared/include \
		tools/blacksharp-i801-test.c -o build/blacksharp-i801-test
