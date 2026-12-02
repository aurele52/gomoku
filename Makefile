DIAGNOSTIC_SRCS := src/diagnostics/Benchmark.cpp \
	src/diagnostics/Reports.cpp

INSPECTION_SRCS := src/web/inspection/Inspector.cpp \
	src/web/inspection/InspectorTrace.cpp

APP_SRCS := src/app/main.cpp \
	src/app/Options.cpp

GAME_SRCS := src/game/Game.cpp \
	src/game/FreeThree.cpp \
	src/game/Transitions.cpp

EVALUATION_SRCS := src/evaluation/Evaluation.cpp \
	src/evaluation/Patterns.cpp \
	src/evaluation/LineLayout.cpp \
	src/evaluation/Incremental.cpp

.DEFAULT_GOAL := all
.DELETE_ON_ERROR:

NAME = Gomoku

# Unique configuration de production.
CXX = clang++
CXXFLAGS = -std=c++17 -O3 -march=native -flto=full \
           -Wall -Wextra -Werror -pthread

CPPFLAGS = -Isrc -DGOMOKU_ENABLE_PARALLEL
CPPFLAGS += $(VERIFY_FLAGS)
DEPFLAGS = -MMD -MP

# Les configurations portables servent uniquement aux tests.
TEST_CXX = c++
TEST_FLAGS = -std=c++17 -O2 -Wall -Wextra -Werror
TEST_FLAGS += $(VERIFY_FLAGS)
TEST_INCLUDES = -Isrc -Itests -Itests/reference

# Sources du moteur.
SEARCH_SRCS = \
    src/search/Search.cpp \
    src/search/Candidates.cpp \
    src/search/Negamax.cpp \
    src/search/RootSearch.cpp \
    src/search/IterativeDeepening.cpp

PARALLEL_SRCS = \
    src/parallel/Parallel.cpp \
    src/parallel/Affinity.cpp \
    src/parallel/LazySMP.cpp \
    src/memory/SharedTT.cpp

CORE_SRCS = \
    $(GAME_SRCS) \
    $(EVALUATION_SRCS) \
    $(SEARCH_SRCS)

PARALLEL_CORE_SRCS = \
    $(PARALLEL_SRCS) \
    $(SEARCH_SRCS) \
    $(GAME_SRCS) \
    $(EVALUATION_SRCS)

SRCS = \
    $(APP_SRCS) $(DIAGNOSTIC_SRCS) \
    $(GAME_SRCS) \
    $(SEARCH_SRCS) \
    src/protocol/Protocol.cpp \
    src/web/HttpServer.cpp \
    src/web/Routes.cpp \
    src/web/WebGame.cpp \
    src/web/GameJson.cpp $(INSPECTION_SRCS) \
    $(EVALUATION_SRCS) \
    $(PARALLEL_SRCS)

OBJS = $(patsubst src/%.cpp,build/%.o,$(SRCS))

CORE_TEST_OBJS = \
    $(patsubst src/%.cpp,build/tests/sequential/%.o,$(CORE_SRCS))

PORTABLE_TEST_OBJS = \
    $(patsubst src/%.cpp,build/tests/portable/%.o,$(PARALLEL_CORE_SRCS))

OPTIMIZED_TEST_OBJS = \
    $(patsubst src/%.cpp,build/%.o,$(PARALLEL_CORE_SRCS))

DEPS = $(OBJS:.o=.d) \
       $(CORE_TEST_OBJS:.o=.d) \
       $(PORTABLE_TEST_OBJS:.o=.d)

HEADERS = $(shell find src tests -type f -name '*.hpp' | sort)

# Compilation du seul executable de production.
all: $(NAME)

$(NAME): $(OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/%.o: src/%.cpp Makefile
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(DEPFLAGS) -c $< -o $@

# Compilation des objets reserves aux tests.
build/tests/sequential/%.o: src/%.cpp Makefile
	@mkdir -p $(@D)
	$(TEST_CXX) $(TEST_FLAGS) $(TEST_INCLUDES) $(DEPFLAGS) -c $< -o $@

build/tests/portable/%.o: src/%.cpp Makefile
	@mkdir -p $(@D)
	$(TEST_CXX) $(TEST_FLAGS) $(TEST_INCLUDES) -pthread \
		-DGOMOKU_ENABLE_PARALLEL $(DEPFLAGS) -c $< -o $@

# Listes des tests existants.
RULE_TESTS = test_smoke \
	test_double_three \
	test_endgame_capture \
	test_rules_extended \
	test_rules_edge_cases \
	test_bitboards \
	test_incremental_five \
	test_apply_undo

EVAL_TESTS = \
	test_evaluation \
	test_incremental \
	test_evaluation_undo \
	test_scoped_evaluation

SEARCH_TESTS = \
	test_search \
	test_iterative \
	test_iterative_depth \
	test_tt \
	test_tt_regression \
	test_tt_compact \
	test_zobrist

TACTICAL_TESTS = \
	test_threat \
	test_threat_fast \
	test_threat_fork \
	test_threat_root \
	test_threat_multicapture

EXTENDED_TESTS = \
	test_threat_capture \
	test_threat_chain \
	test_threat_local \
	test_threat_quality \
	test_threat_real_sequence \
	test_threat_single_block \
	test_threat_single_chain \
	test_threat_single_finish \
	test_threat_unique_five \
	test_threat_extended

QUICK_TESTS = \
	$(RULE_TESTS) \
	$(EVAL_TESTS) \
	$(SEARCH_TESTS) \
	$(TACTICAL_TESTS)

ALL_TESTS = $(QUICK_TESTS) $(EXTENDED_TESTS)
TEST_BINS = $(addprefix build/tests/bin/,$(ALL_TESTS))

PORTABLE_TESTS = \
    build/tests/bin/test_shared_tt \
    build/tests/bin/test_shared_tt_locks

OPTIMIZED_TESTS = \
    build/tests/bin/test_shared_tt_atomic \
    build/tests/bin/test_search_integration

PARALLEL_TESTS = $(PORTABLE_TESTS) $(OPTIMIZED_TESTS)

vpath %.cpp $(sort $(dir $(wildcard tests/*/test_*.cpp)))

$(TEST_BINS): build/tests/bin/%: %.cpp $(CORE_TEST_OBJS) $(HEADERS) Makefile
	@mkdir -p $(@D)
	$(TEST_CXX) $(TEST_FLAGS) $(TEST_INCLUDES) \
		$(DEPFLAGS) -MF $@.d -MT $@ \
		$< $(CORE_TEST_OBJS) -o $@

$(PORTABLE_TESTS): build/tests/bin/%: %.cpp $(PORTABLE_TEST_OBJS) $(HEADERS) Makefile
	@mkdir -p $(@D)
	$(TEST_CXX) $(TEST_FLAGS) $(TEST_INCLUDES) \
		-pthread -DGOMOKU_ENABLE_PARALLEL \
		$(DEPFLAGS) -MF $@.d -MT $@ \
		$< $(PORTABLE_TEST_OBJS) -o $@

$(OPTIMIZED_TESTS): build/tests/bin/%: %.cpp $(OPTIMIZED_TEST_OBJS) $(HEADERS) Makefile
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) $(TEST_INCLUDES) \
		$(DEPFLAGS) -MF $@.d -MT $@ \
		$< $(OPTIMIZED_TEST_OBJS) -o $@

check-rules: $(addprefix build/tests/bin/,$(RULE_TESTS))
	@set -e; for test in $^; do echo "===== $$test ====="; ./$$test; done

check-evaluation: $(addprefix build/tests/bin/,$(EVAL_TESTS))
	@set -e; for test in $^; do echo "===== $$test ====="; ./$$test; done

check-search: $(addprefix build/tests/bin/,$(SEARCH_TESTS))
	@set -e; for test in $^; do echo "===== $$test ====="; ./$$test; done

check-tactics: $(addprefix build/tests/bin/,$(TACTICAL_TESTS))
	@set -e; for test in $^; do echo "===== $$test ====="; ./$$test; done

check-extended: $(addprefix build/tests/bin/,$(EXTENDED_TESTS))
	@set -e; for test in $^; do echo "===== $$test ====="; ./$$test; done

check-parallel: $(PARALLEL_TESTS)
	@set -e; for test in $^; do echo "===== $$test ====="; ./$$test; done

check-coverage: $(NAME)
	python3 scripts/coverage/check_coverage.py

check-differential: $(NAME)
	bash scripts/tests/check_differential.sh

check: $(NAME) check-rules check-evaluation check-search check-tactics
	python3 scripts/tests/test_tactics.py
	@echo "===== CHECK PASS ====="

check-web: $(NAME)
	python3 scripts/tests/test_web.py

check-all:
	$(MAKE) check
	$(MAKE) check-extended
	$(MAKE) check-coverage
	$(MAKE) check-differential
	$(MAKE) check-parallel
	@echo "===== CHECK-ALL PASS ====="

clean-tests:
	rm -rf build/tests

clean: clean-tests
	rm -rf build

fclean: clean
	rm -f $(NAME)

re: fclean
	$(MAKE) all

-include $(DEPS)
-include $(addsuffix .d,$(TEST_BINS) $(PARALLEL_TESTS))

.PHONY: all clean fclean re clean-tests \
        check check-all check-rules check-evaluation check-search \
        check-tactics check-extended check-coverage \
        check-differential check-parallel check-web


# Qualite du code
CLANG_FORMAT ?= clang-format
CLANG_TIDY ?= clang-tidy

FORMAT_SOURCES := $(shell find src tests -type f \
    \( -name '*.cpp' -o -name '*.hpp' \
       -o -name '*.cc' -o -name '*.h' \) | sort)

format:
	$(CLANG_FORMAT) --style=file -i $(FORMAT_SOURCES)

check-format:
	$(CLANG_FORMAT) --style=file --dry-run --Werror $(FORMAT_SOURCES)
	@echo "FORMAT=PASS"

lint:
	$(CLANG_TIDY) $(SRCS) -- $(CPPFLAGS) $(CXXFLAGS)

.PHONY: format check-format lint


test: check

check-smoke: build/tests/bin/test_smoke
	./build/tests/bin/test_smoke

.PHONY: test check-smoke
