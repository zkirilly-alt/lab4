#include "binary_search_tree.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <memory>
#include <random>
#include <set>
#include <utility>

using Tree = BinarySearchTree<int>;

template<class Function>
concept IntReducer = requires(const BinarySearchTree<int>& tree, Function f) {
    tree.reduce(0, f);
};

template<class Function>
concept IntFilter = requires(const BinarySearchTree<int>& tree, Function f) {
    tree.where(f);
};

TEST(BinarySearchTree, FunctionConstraints) {
    using Sum = int (*)(int, int);
    using Print = void (*)(int, int);
    using Positive = bool (*)(int);

    constexpr bool acceptsSum = IntReducer<Sum>;
    constexpr bool acceptsPrint = IntReducer<Print>;
    constexpr bool acceptsFilter = IntFilter<Positive>;
    constexpr bool acceptsWrongFilter = IntFilter<Sum>;

    EXPECT_TRUE(acceptsSum);
    EXPECT_FALSE(acceptsPrint);
    EXPECT_TRUE(acceptsFilter);
    EXPECT_FALSE(acceptsWrongFilter);
}

TEST(BinarySearchTree, MoveThreadedTree) {
    auto source = Tree::fromString("{4}({2}()[])[{6}()[]]");
    auto target = Tree::fromString("{8}()[]");
    source.threadInOrder();
    const std::array expected{2, 4, 6};

    target = std::move(source);
    source.insert(1);
    const auto values = target.threadedValues();

    EXPECT_TRUE(std::ranges::equal(values, expected));
    EXPECT_FALSE(target.contains(8));
    EXPECT_EQ(source.atPath(""), 1);
    EXPECT_THROW(source.threadedValues(), std::logic_error);
}

TEST(Ownership, NewRootHasNoChildren) {
    Tree tree;

    tree.insert(8);

    EXPECT_EQ(tree.toString(), "{8}()[]");
    EXPECT_FALSE(std::copy_constructible<Tree>);
    EXPECT_TRUE(std::movable<Tree>);
}

TEST(Ownership, MovingAndDestroyingTreeReleasesKeys) {
    auto key = std::make_shared<int>(17);
    std::weak_ptr<int> observer = key;

    {
        BinarySearchTree<std::shared_ptr<int>> tree;
        tree.insert(key);
        key.reset();
        auto moved = std::move(tree);
        EXPECT_EQ(observer.use_count(), 1);
    }

    EXPECT_TRUE(observer.expired());
}

std::string rightChain(int size) {
    std::string text;
    for (int i = 0; i < size; ++i) {
        text += "{" + std::to_string(i) + "}()[";
    }
    text.append(size, ']');
    return text;
}

TEST(Ownership, ClearDeepTreeAndReuseIt) {
    auto tree = Tree::fromString(rightChain(20000));

    tree.clear();
    tree.insert(4);

    EXPECT_EQ(tree.toString(), "{4}()[]");
}

TEST(InsertAndFind, EmptyTreeHasNoKeys) {
    Tree tree;

    const bool found = tree.contains(8);

    EXPECT_FALSE(found);
}

TEST(InsertAndFind, InsertionKeepsOrderingAndRejectsDuplicate) {
    Tree tree;
    tree.insert(8);

    const bool left = tree.insert(4);
    const bool right = tree.insert(12);
    const bool duplicate = tree.insert(4);

    EXPECT_TRUE(left);
    EXPECT_TRUE(right);
    EXPECT_FALSE(duplicate);
    EXPECT_EQ(tree.toString(), "{8}({4}()[])[{12}()[]]");
    EXPECT_TRUE(tree.contains(12));
    EXPECT_FALSE(tree.contains(16));
}

TEST(Remove, MissingKeyLeavesTreeUnchanged) {
    Tree empty;
    auto tree = Tree::fromString("{4}()[]");

    const bool fromEmpty = empty.remove(4);
    const bool missing = tree.remove(5);

    EXPECT_FALSE(fromEmpty);
    EXPECT_FALSE(missing);
    EXPECT_EQ(tree.toString(), "{4}()[]");
}

TEST(Remove, LeafLeavesSiblingInPlace) {
    auto tree = Tree::fromString("{8}({4}()[])[{12}()[]]");

    const bool removed = tree.remove(4);

    EXPECT_TRUE(removed);
    EXPECT_EQ(tree.toString(), "{8}()[{12}()[]]");
}

TEST(Remove, OnlyChildReplacesParent) {
    auto tree = Tree::fromString("{8}({4}()[{6}()[]])[{12}({10}()[])[]]");

    tree.remove(4);
    tree.remove(12);

    EXPECT_EQ(tree.toString(), "{8}({6}()[])[{10}()[]]");
}

TEST(Remove, SuccessorKeepsItsRightChild) {
    Tree tree;
    for (int value : {8, 4, 12, 2, 6, 10, 14, 11}) {
        tree.insert(value);
    }

    const bool removed = tree.remove(8);

    EXPECT_TRUE(removed);
    EXPECT_EQ(tree.atPath(""), 10);
    EXPECT_EQ(tree.atPath("RL"), 11);
    EXPECT_EQ(tree.atPath("LL"), 2);
    EXPECT_EQ(tree.atPath("LR"), 6);
    EXPECT_EQ(tree.atPath("RR"), 14);
    EXPECT_FALSE(tree.contains(8));
}

TEST(Remove, LastRootLeavesEmptyTree) {
    Tree tree;
    tree.insert(8);

    const bool removed = tree.remove(8);

    EXPECT_TRUE(removed);
    EXPECT_TRUE(tree.toString().empty());
}

TEST(Traversal, SixOrdersVisitEachNodeOnce) {
    const auto tree = Tree::fromString("{4}({2}()[])[{6}()[]]");
    const std::string before = tree.toString();
    const std::array<std::pair<std::string, std::array<int, 3>>, 6> cases{{
        {"КЛП", {4, 2, 6}}, {"КПЛ", {4, 6, 2}}, {"ЛКП", {2, 4, 6}},
        {"ЛПК", {2, 6, 4}}, {"ПКЛ", {6, 4, 2}}, {"ПЛК", {6, 2, 4}}
    }};

    for (const auto& [order, expected] : cases) {
        const auto values = tree.traverse(order);

        EXPECT_TRUE(std::ranges::equal(values, expected)) << order;
    }
    EXPECT_EQ(tree.toString(), before);
}

TEST(Traversal, EmptyAndInvalidOrders) {
    Tree tree;

    const auto values = tree.traverse("LKR");

    EXPECT_TRUE(values.empty());
    EXPECT_THROW(tree.traverse("KKR"), std::invalid_argument);
    EXPECT_THROW(tree.traverse("KL"), std::invalid_argument);
    EXPECT_THROW(tree.traverse("KLX"), std::invalid_argument);
}

TEST(Traversal, AppliesOrderInEachSubtree) {
    auto tree = Tree::fromString("{4}({2}({1}()[])[{3}()[]])[{6}()[]]");
    const std::array expected{1, 3, 2, 6, 4};

    const auto postorder = tree.traverse("LRK");

    EXPECT_TRUE(std::ranges::equal(postorder, expected));
}

int checkHeight(const DynamicArray<Tree::Branch>& branches, int index) {
    if (index == -1) {
        return 0;
    }
    const int left = checkHeight(branches, branches[index].left);
    const int right = checkHeight(branches, branches[index].right);

    EXPECT_LE(std::abs(left - right), 1);
    return 1 + std::max(left, right);
}

void expectBalanced(const DynamicArray<Tree::Branch>& branches, int expectedHeight) {
    const auto root = std::ranges::find(branches, 0, &Tree::Branch::depth);
    ASSERT_NE(root, branches.end());
    EXPECT_EQ(checkHeight(branches, root - branches.begin()), expectedHeight);
}

TEST(Balance, PreservesEveryKeyAndBalancesEveryNode) {
    auto tree = Tree::fromString(rightChain(100));
    const auto before = tree.traverse("LKR");
    bool clipped = false;

    tree.balance();
    const auto balanced = tree.toString();
    tree.balance();

    EXPECT_EQ(tree.toString(), balanced);
    EXPECT_TRUE(std::ranges::equal(tree.traverse("LKR"), before));
    const auto branches = tree.branches(100, clipped);
    ASSERT_EQ(branches.size(), 100u);
    EXPECT_FALSE(clipped);
    expectBalanced(branches, 7);
}

TEST(Balance, EmptyAndSingleNode) {
    Tree empty;
    auto single = Tree::fromString("{3}()[]");

    empty.balance();
    single.balance();

    EXPECT_TRUE(empty.toString().empty());
    EXPECT_EQ(single.toString(), "{3}()[]");
}

TEST(Balance, SortedInsertionsBecomePerfectTree) {
    Tree tree;
    for (int i = 1; i <= 7; ++i) {
        tree.insert(i);
    }

    tree.balance();

    EXPECT_EQ(tree.atPath(""), 4);
    EXPECT_EQ(tree.atPath("ЛЛ"), 1);
    EXPECT_EQ(tree.atPath("ПП"), 7);
}

TEST(Functional, MapChangesTypeAndMergesDuplicates) {
    const auto source = Tree::fromString("{4}({2}()[])[{6}()[]]");
    const auto before = source.toString();
    int calls = 0;

    const auto mapped = source.map([&](int value) {
        ++calls;
        return std::to_string(value / 4);
    });

    EXPECT_EQ(calls, 3);
    EXPECT_EQ(source.toString(), before);
    EXPECT_TRUE(std::ranges::equal(mapped.traverse("LKR"), std::array{"0", "1"}));
}

TEST(Functional, MapRespectsCustomOrder) {
    const auto tree = Tree::fromString("{4}({2}()[])[{6}()[]]");

    const auto mapped = tree.map([](int value) { return value * 2; }, std::greater<int>{});

    EXPECT_EQ(mapped.atPath("L"), 12);
    EXPECT_EQ(mapped.atPath("R"), 4);
}

TEST(Functional, WherePreservesSourceAndCanReturnNothing) {
    const auto tree = Tree::fromString("{4}({2}()[])[{6}()[]]");
    const auto before = tree.toString();

    const auto filtered = tree.where([](int value) { return value > 2; });
    const auto empty = tree.where([](int value) { return value > 6; });

    EXPECT_TRUE(std::ranges::equal(filtered.traverse("LKR"), std::array{4, 6}));
    EXPECT_TRUE(empty.toString().empty());
    EXPECT_EQ(tree.toString(), before);
}

TEST(Functional, ReduceUsesSeedAndVisitsEveryKeyInOrder) {
    const auto tree = Tree::fromString("{4}({2}()[])[{6}()[]]");
    const auto append = [](int total, int value) { return total * 10 + value; };

    const auto result = tree.reduce(1, append);
    const auto empty = Tree{}.reduce(1, append);

    EXPECT_EQ(result, 1246);
    EXPECT_EQ(empty, 1);
    EXPECT_EQ(tree.reduce(10, std::plus<>{}), 22);
}

TEST(Functional, RejectsNullFunctionsEvenForEmptyTree) {
    Tree tree;
    int (*transform)(int) = nullptr;
    bool (*filter)(int) = nullptr;
    int (*combine)(int, int) = nullptr;

    EXPECT_THROW(tree.map(transform), std::invalid_argument);
    EXPECT_THROW(tree.where(filter), std::invalid_argument);
    EXPECT_THROW(tree.reduce(0, combine), std::invalid_argument);

    EXPECT_TRUE(tree.toString().empty());
}

TEST(Functional, RejectsEmptyStandardFunctions) {
    const auto tree = Tree::fromString("{4}({2}()[])[{6}()[]]");
    const auto before = tree.toString();
    std::function<int(int)> transform;
    std::function<bool(int)> filter;
    std::function<int(int, int)> combine;

    EXPECT_THROW(tree.map(transform), std::invalid_argument);
    EXPECT_THROW(tree.where(filter), std::invalid_argument);
    EXPECT_THROW(tree.reduce(0, combine), std::invalid_argument);

    EXPECT_EQ(tree.toString(), before);
}

TEST(Functional, NonemptyStandardFunctionsWork) {
    const auto tree = Tree::fromString("{4}({2}()[])[{6}()[]]");
    std::function<int(int)> transform = [](int key) { return key + 1; };
    std::function<bool(int)> filter = [](int key) { return key > 4; };
    std::function<int(int, int)> combine = std::plus<>{};

    const auto mapped = tree.map(transform);
    const auto filtered = tree.where(filter);
    const int sum = tree.reduce(0, combine);

    EXPECT_TRUE(std::ranges::equal(mapped.traverse("ЛКП"), std::array{3, 5, 7}));
    EXPECT_TRUE(std::ranges::equal(filtered.traverse("ЛКП"), std::array{6}));
    EXPECT_EQ(sum, 12);
}

TEST(Threads, RepeatAndMovePreserveStructureAndOrder) {
    auto tree = Tree::fromString("{4}({2}({1}()[])[{3}()[]])[{6}({5}()[])[{7}()[]]]");
    const auto before = tree.toString();
    const std::array expected{1, 2, 3, 4, 5, 6, 7};

    tree.threadInOrder();
    tree.threadInOrder();
    auto moved = std::move(tree);

    EXPECT_EQ(moved.toString(), before);
    EXPECT_TRUE(std::ranges::equal(moved.threadedValues(), expected));
    EXPECT_TRUE(tree.toString().empty());
}

TEST(Threads, EmptyTreeCanBeThreaded) {
    Tree tree;

    tree.threadInOrder();

    EXPECT_TRUE(tree.threadedValues().empty());
}

TEST(Threads, EachMutationRequiresNewThreads) {
    auto check = [](auto change) {
        auto tree = Tree::fromString("{4}({2}()[])[{6}()[]]");
        tree.threadInOrder();

        change(tree);

        EXPECT_THROW(tree.threadedValues(), std::logic_error);
    };

    check([](Tree& tree) { tree.insert(1); });
    check([](Tree& tree) { tree.remove(4); });
    check([](Tree& tree) { tree.balance(); });
    check([](Tree& tree) { tree.clear(); });
}

TEST(Serialization, FailedLoadPreservesCurrentTree) {
    auto tree = Tree::fromString("{4}({2}()[])[{6}()[]]");
    const auto before = tree.toString();

    EXPECT_THROW(tree = Tree::fromString("{2}({3}()[])[]"), std::invalid_argument);

    EXPECT_EQ(tree.toString(), before);
}

TEST(Serialization, LatinAndRussianFormatsAgree) {
    const auto tree = Tree::fromString("{4}({2}()[])[{6}()[]]");

    const auto text = tree.toString("[R](L){K}");
    const auto restored = Tree::fromString(text, "[П](Л){К}");

    EXPECT_EQ(text, tree.toString("[П](Л){К}"));
    EXPECT_EQ(restored.toString(), tree.toString());
}

TEST(Subtree, ExtractedCopyIsIndependent) {
    auto tree = Tree::fromString("{8}({4}({2}()[])[{6}()[]])[{12}()[]]");
    auto extracted = tree.subtree(4);
    const bool contained = tree.containsSubtree(extracted);

    extracted.remove(2);

    EXPECT_TRUE(contained);
    EXPECT_TRUE(tree.contains(2));
    EXPECT_FALSE(tree.containsSubtree(extracted));
    EXPECT_TRUE(tree.containsSubtree(Tree{}));
    EXPECT_FALSE(tree.containsSubtree(Tree::fromString("{10}()[]")));
    EXPECT_THROW(tree.subtree(1), std::out_of_range);
}

TEST(Subtree, SameKeysInDifferentShapeDoNotMatch) {
    auto tree = Tree::fromString("{4}({2}({1}()[])[])[{6}()[]]");
    auto other = Tree::fromString("{4}({1}()[{2}()[]])[{6}()[]]");

    const bool matches = tree.containsSubtree(other);

    EXPECT_FALSE(matches);
}

TEST(Merge, BalancedUnionPreservesBothInputs) {
    auto first = Tree::fromString("{8}({4}({2}()[])[{6}()[]])[{12}()[]]");
    auto second = Tree::fromString("{10}({8}()[])[]");
    const auto beforeFirst = first.toString();
    const auto beforeSecond = second.toString();
    bool clipped = false;

    const auto merged = first.merge(second);
    const auto branches = merged.branches(6, clipped);

    EXPECT_TRUE(std::ranges::equal(merged.traverse("LKR"), std::array{2, 4, 6, 8, 10, 12}));
    EXPECT_EQ(first.toString(), beforeFirst);
    EXPECT_EQ(second.toString(), beforeSecond);
    EXPECT_FALSE(clipped);
    ASSERT_EQ(branches.size(), 6u);
    expectBalanced(branches, 3);
}

TEST(Merge, EmptyInputs) {
    Tree empty;
    const auto tree = Tree::fromString("{2}({1}()[])[]");

    const auto left = empty.merge(tree);
    const auto right = tree.merge(empty);
    const auto neither = empty.merge(empty);

    EXPECT_TRUE(std::ranges::equal(left.traverse("LKR"), std::array{1, 2}));
    EXPECT_TRUE(std::ranges::equal(right.traverse("LKR"), std::array{1, 2}));
    EXPECT_TRUE(neither.toString().empty());
}

TEST(Paths, AbsoluteAndRelativePaths) {
    auto tree = Tree::fromString("{8}({4}({2}()[])[{6}()[]])[{12}()[]]");

    const auto absolute = tree.atPath("ЛП");
    const auto relative = tree.atPath(4, "R");

    EXPECT_EQ(absolute, 6);
    EXPECT_EQ(relative, absolute);
    EXPECT_EQ(tree.atPath(""), 8);
    EXPECT_EQ(tree.atPath(4, ""), 4);
    EXPECT_EQ(tree.atPath("L"), tree.atPath("Л"));
    EXPECT_EQ(tree.atPath("R"), tree.atPath("П"));
}

TEST(Paths, InvalidDirectionsAndMissingNodesAreDifferentErrors) {
    auto tree = Tree::fromString("{4}()[]");

    EXPECT_THROW(tree.atPath("LL"), std::out_of_range);
    EXPECT_THROW(tree.atPath(9, "L"), std::out_of_range);
    EXPECT_THROW(tree.atPath("X"), std::invalid_argument);
    EXPECT_THROW(tree.atPath("LLX"), std::invalid_argument);

    EXPECT_EQ(tree.toString(), "{4}()[]");
}

TEST(BinarySearchTree, Formats) {
    const auto tree = Tree::fromString("{2}({1}()[])[{3}()[]]");
    const std::array<std::pair<std::string, std::string>, 6> cases{{
        {"{К}(Л)[П]", "{2}({1}()[])[{3}()[]]"},
        {"{К}[П](Л)", "{2}[{3}[]()]({1}[]())"},
        {"(Л){К}[П]", "((){1}[]){2}[(){3}[]]"},
        {"(Л)[П]{К}", "(()[]{1})[()[]{3}]{2}"},
        {"[П](Л){К}", "[[](){3}]([](){1}){2}"},
        {"[П]{К}(Л)", "[[]{3}()]{2}([]{1}())"}
    }};
    for (const auto& [format, expected] : cases) {
        EXPECT_EQ(tree.toString(format), expected) << format;
        EXPECT_EQ(Tree::fromString(expected, format).toString(), tree.toString()) << format;
    }

    const std::string mixed = "{Л]{К}[П}";
    EXPECT_EQ(Tree::fromString(tree.toString(mixed), mixed).toString(), tree.toString());
}

TEST(BinarySearchTree, InvalidInput) {
    EXPECT_TRUE(Tree::fromString("  ").toString().empty());
    EXPECT_THROW(Tree::fromString("{2}()[]x"), std::invalid_argument);
    EXPECT_THROW(Tree::fromString("{2}()["), std::invalid_argument);
    EXPECT_THROW(Tree::fromString("{2}({3}()[])[]"), std::invalid_argument);
    EXPECT_THROW(Tree::fromString("{2}({2}()[])[]"), std::invalid_argument);
    EXPECT_THROW(Tree{}.toString("{K}(L)[L]"), std::invalid_argument);
    EXPECT_THROW(Tree{}.toString("{L]K"), std::invalid_argument);
}

TEST(BinarySearchTree, DeepTree) {
    constexpr int size = 20000;
    const auto text = rightChain(size);

    auto tree = Tree::fromString(text);

    EXPECT_TRUE(tree.toString() == text);
    EXPECT_TRUE(tree.contains(size - 1));
    EXPECT_TRUE(tree.subtree(1).contains(size - 1));

    tree.balance();
    EXPECT_EQ(tree.atPath(""), size / 2);
    EXPECT_TRUE(tree.contains(size - 1));
}

TEST(BinarySearchTree, MatchesStdSet) {
    BinarySearchTree<int> tree;
    std::set<int> reference;
    std::mt19937 random(17);
    std::uniform_int_distribution<int> valueDistribution(-300, 300);
    std::uniform_int_distribution<int> actionDistribution(0, 2);
    for (int i = 0; i < 5000; ++i) {
        const int value = valueDistribution(random);
        const int action = actionDistribution(random);
        if (action == 0) {
            ASSERT_EQ(tree.insert(value), reference.insert(value).second) << value;
        } else if (action == 1) {
            ASSERT_EQ(tree.remove(value), reference.erase(value) != 0) << value;
        } else {
            ASSERT_EQ(tree.contains(value), reference.count(value) != 0) << value;
        }
    }

    tree.threadInOrder();
    const auto values = tree.threadedValues();
    EXPECT_TRUE(std::ranges::equal(values, reference));
}

TEST(BinarySearchTree, DrawingBranches) {
    BinarySearchTree<int> tree;
    for (int key : {1, 22, 12, 4, 33, 634, 43}) {
        tree.insert(key);
    }

    bool clipped = false;
    auto branches = tree.branches(7, clipped);
    ASSERT_EQ(branches.size(), 7u);
    EXPECT_FALSE(clipped);
    EXPECT_EQ(*branches[0].key, 1);
    EXPECT_EQ(branches[0].left, -1);
    EXPECT_EQ(branches[0].right, 3);
    EXPECT_EQ(*branches[3].key, 22);
    EXPECT_EQ(branches[3].left, 2);
    EXPECT_EQ(branches[3].right, 4);
    EXPECT_EQ(*branches[5].key, 43);
    EXPECT_EQ(branches[5].depth, 4);

    branches = tree.branches(2, clipped);
    ASSERT_EQ(branches.size(), 2u);
    EXPECT_TRUE(clipped);
    EXPECT_EQ(branches[1].left, -1);
    EXPECT_EQ(branches[1].right, -1);
}

TEST(BinarySearchTree, FullDrawingBranchesForDeepAndBalancedTrees) {
    constexpr int size = 20000;
    auto tree = Tree::fromString(rightChain(size));

    const auto deep = tree.branches();
    tree.balance();
    const auto balanced = tree.branches();

    ASSERT_EQ(deep.size(), size);
    ASSERT_EQ(balanced.size(), size);
    EXPECT_EQ(deep[size - 1].depth, size - 1);
    EXPECT_EQ(deep[size - 2].right, size - 1);
    EXPECT_EQ(*balanced[0].key, 0);
    EXPECT_EQ(*balanced[size - 1].key, size - 1);
    EXPECT_LT(balanced[size - 1].depth, 20);
}
