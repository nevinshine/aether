.PHONY: all test clean

all: test

test:
	@echo "Running Aether 1.0 test suite..."
	@chmod +x stage*.sh
	@./stage1_basic.sh
	@./stage2_pie.sh
	@./stage3_dependencies.sh
	@./stage4_relocations_constructors.sh
	@./stage5_lazy.sh
	@./stage6_tls_ie.sh
	@./stage7_tls_gd.sh
	@echo "All tests passed successfully!"

clean:
	rm -f programs/*/*.o programs/*/*.so programs/*/test_* .test_*
