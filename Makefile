# Makefile — loi tat cho CMake. Go `make help` de xem cac lenh.
#
#   build/          Debug, chi core + test        (make build / make test)
#   build-asan/     Debug + ASan/UBSan, giong CI  (make asan)
#   build-check/    Debug, core + addon + test    (make check)
#   build-release/  Release, addon, prefix /usr   (make install)

NPROC   := $(shell nproc)
PREFIX  ?= /usr

# Log debug: thu muc rieng cua user trong RAM (tmpfs, quyen 700), tu mat khi dang xuat/khoi dong lai.
LOG_DIR  := $(or $(XDG_RUNTIME_DIR),/tmp)/fcitx5-telexkey
LOG_FILE := $(LOG_DIR)/telexkey.log

.DEFAULT_GOAL := all
.PHONY: all help build test asan check release install restart log log-off rebuild clean

all: test ## Mac dinh: build core + chay test

help: ## Liet ke cac lenh
	@grep -E '^[a-z-]+:.*## ' $(MAKEFILE_LIST) | awk -F':.*## ' '{printf "  make %-8s %s\n", $$1, $$2}'

build: ## Build core + test (Debug, khong addon)
	cmake -B build -DBUILD_ADDON=OFF -DCMAKE_BUILD_TYPE=Debug
	cmake --build build -j$(NPROC)

test: build ## Chay unit test
	ctest --test-dir build --output-on-failure

asan: ## Chay test voi AddressSanitizer + UBSan (giong job core-only tren CI)
	cmake -B build-asan -DBUILD_ADDON=OFF -DCMAKE_BUILD_TYPE=Debug \
		-DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g"
	cmake --build build-asan -j$(NPROC)
	ctest --test-dir build-asan --output-on-failure

check: ## Build ca addon Fcitx5 + chay test (bat loi bien dich addon truoc khi push)
	cmake -B build-check -DCMAKE_BUILD_TYPE=Debug
	cmake --build build-check -j$(NPROC)
	ctest --test-dir build-check --output-on-failure

release: ## Build addon ban Release de cai dat
	cmake -B build-release -DCMAKE_BUILD_TYPE=Release -DENABLE_TESTS=OFF -DCMAKE_INSTALL_PREFIX=$(PREFIX)
	cmake --build build-release -j$(NPROC)

install: release ## Cai addon vao he thong (can sudo), sau do chay `make restart`
	sudo cmake --install build-release
	-sudo gtk-update-icon-cache -q -t -f $(PREFIX)/share/icons/hicolor

restart: ## Khoi dong lai Fcitx5 de nap addon vua cai
	fcitx5 -rd

# Log ghi MOI chu ban go (ca mat khau neu app khong bao o mat khau) -> nho `make log-off`.
log: ## Khoi dong lai Fcitx5 co log debug TelexKey va xem truc tiep (Ctrl+C: thoi xem, log van ghi)
	@mkdir -p -m 700 $(LOG_DIR)
	@umask 077; setsid fcitx5 -r --verbose=telexkey=5 > $(LOG_FILE) 2>&1 < /dev/null &
	@sleep 1
	@echo "Log: $(LOG_FILE)  (trong RAM, tu xoa khi khoi dong lai). Tat log: make log-off"
	@tail -n +1 -f $(LOG_FILE) | addon/utils/telexkey-log.sh

log-off: ## Tat log debug (khoi dong lai Fcitx5 binh thuong) va xoa file log
	fcitx5 -rd
	@rm -rf $(LOG_DIR)
	@echo "Da tat log va xoa $(LOG_DIR)"

rebuild: ## Xoa sach roi build + test lai tu dau
	$(MAKE) clean
	$(MAKE) test

clean: ## Xoa moi thu muc build
	rm -rf build build-asan build-check build-release cmake-build-debug

#mkdir -p build && cd build
#cmake .. -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_BUILD_TYPE=Release
#sudo make install
#fcitx5 -rd
#fcitx5-configtool