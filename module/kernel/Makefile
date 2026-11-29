obj-m += bgmi_stealth.o

PWD := $(shell pwd)

all:
	$(MAKE) -C $(KDIR) M=$(PWD) ARCH=$(ARCH) CROSS_COMPILE=$(CROSS_COMPILE) modules

modules: all

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
