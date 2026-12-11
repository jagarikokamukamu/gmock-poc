CXX      := g++
CXXFLAGS := -std=c++14 -Wall -Wextra -Wpedantic -O2 -Iinclude
TEST_CXXFLAGS := -std=c++14 -Wall -Wextra -Wpedantic -g -O0 -Iinclude -Itests -I/usr/local/include
GTEST_LIBS    := -L/usr/local/lib64 -L/usr/local/lib -lgmock -lgtest -lgtest_main -lpthread

BUILD_DIR     ?= build
OBJ_DIR       := $(BUILD_DIR)/obj
TEST_OBJ_DIR  := $(BUILD_DIR)/test_obj

# プロダクションソース（main.cpp を除いた共通オブジェクトをテストでもそのままリンクする）
ALL_SRCS := $(wildcard src/*.cpp)
LIB_SRCS := $(filter-out src/main.cpp, $(ALL_SRCS))
LIB_OBJS := $(patsubst src/%.cpp, $(OBJ_DIR)/%.o, $(LIB_SRCS))
MAIN_OBJ := $(OBJ_DIR)/main.o

# ==============================================================================
# ヘッダオンリーモックで完結するテスト (Seam-1〜3, Behavior-1〜3, 応用編)
#   tests/test_*.cpp を自動検出するため、テストやモックヘッダを追加しても
#   この Makefile の編集は不要。
# ==============================================================================
UNIT_TEST_SRCS := $(wildcard tests/test_*.cpp)
UNIT_TEST_OBJS := $(patsubst tests/%.cpp, $(TEST_OBJ_DIR)/%.o, $(UNIT_TEST_SRCS))
UNIT_TEST_BIN  := $(BUILD_DIR)/unit_tests

# ==============================================================================
# リンク時すり替えテスト (Seam-4: Link Seam)
#   本物の legacy_c_api.o とシンボル衝突するため、通常テストとは別リンクになる。
#   HAL 等の下位レイヤーをプロジェクト一律で 1 箇所だけ差し替える用途なら実用的だが、
#   テストごとに個別の .o を差し替え始めると専用ルールが増殖するため個別乱用は避ける。
# ==============================================================================
LINK_SEAM_BIN  := $(BUILD_DIR)/test_seam_04_link_seam
LINK_SEAM_LIB_OBJS := $(filter-out $(OBJ_DIR)/legacy_c_api.o, $(LIB_OBJS))
LINK_SEAM_SRCS := tests/link_seam/test_seam_04_link_seam.cpp tests/link_seam/fake_legacy_c_api.cpp
LINK_SEAM_OBJS := $(patsubst tests/link_seam/%.cpp, $(TEST_OBJ_DIR)/link_seam_%.o, $(LINK_SEAM_SRCS))

APP_BIN := $(BUILD_DIR)/app

.PHONY: all test test-unit test-link-seam test-asan clean

all: $(APP_BIN)

$(APP_BIN): $(LIB_OBJS) $(MAIN_OBJ)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(OBJ_DIR)/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(TEST_OBJ_DIR)/%.o: tests/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(TEST_CXXFLAGS) -MMD -MP -c $< -o $@

$(TEST_OBJ_DIR)/link_seam_%.o: tests/link_seam/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(TEST_CXXFLAGS) -MMD -MP -c $< -o $@

$(UNIT_TEST_BIN): $(LIB_OBJS) $(UNIT_TEST_OBJS)
	@mkdir -p $(dir $@)
	$(CXX) $(TEST_CXXFLAGS) $^ $(GTEST_LIBS) -o $@

$(LINK_SEAM_BIN): $(LINK_SEAM_LIB_OBJS) $(LINK_SEAM_OBJS)
	@mkdir -p $(dir $@)
	$(CXX) $(TEST_CXXFLAGS) $^ $(GTEST_LIBS) -o $@

test-unit: $(UNIT_TEST_BIN)
	./$(UNIT_TEST_BIN)

test-link-seam: $(LINK_SEAM_BIN)
	./$(LINK_SEAM_BIN)

test: test-unit test-link-seam

# AddressSanitizer + UndefinedBehaviorSanitizer で全テストを実行
test-asan:
	$(MAKE) test \
		BUILD_DIR=build/asan \
		CXXFLAGS="-std=c++14 -Wall -Wextra -Wpedantic -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer -Iinclude" \
		TEST_CXXFLAGS="-std=c++14 -Wall -Wextra -Wpedantic -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer -Iinclude -Itests -I/usr/local/include"

clean:
	rm -rf build

-include $(LIB_OBJS:.o=.d) $(MAIN_OBJ:.o=.d) $(UNIT_TEST_OBJS:.o=.d) $(LINK_SEAM_OBJS:.o=.d)
