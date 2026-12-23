BUILD_DIR ?= build
.PHONY: install run-server run-client run-client-gui lint clean
install:
	cmake -S . -B $(BUILD_DIR)
	cmake --build $(BUILD_DIR) -j
run-server: install
	./$(BUILD_DIR)/tap-server
run-client: install
	./$(BUILD_DIR)/tap-cli
run-client-gui: install
	./$(BUILD_DIR)/tap-gui
lint:
	@find src -name '*.cpp' -o -name '*.h' | xargs -r clang-format --dry-run --Werror
clean:
	rm -rf $(BUILD_DIR)
