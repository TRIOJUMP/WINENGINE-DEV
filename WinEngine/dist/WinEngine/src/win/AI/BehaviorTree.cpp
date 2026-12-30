#include <win/AI/BehaviorTree.hpp>
#include <stdexcept>
#include <random>
#include <iostream>

namespace win {

// =========================================================
// SEQUENCE
// =========================================================
BTSequence::BTSequence(const std::string& name) {
    m_name = name;
}

BTSequence& BTSequence::add(BTNodePtr child) {
    m_children.push_back(std::move(child));
    return *this;
}

BTStatus BTSequence::tick(BTContext& ctx) {
    while (m_current < (int)m_children.size()) {
        BTStatus s = m_children[m_current]->tick(ctx);
        if (s == BTStatus::Failure) {
            m_current = 0;
            return BTStatus::Failure;
        }
        if (s == BTStatus::Running) {
            return BTStatus::Running;
        }
        m_current++;
    }
    m_current = 0;
    return BTStatus::Success;
}

void BTSequence::reset() {
    m_current = 0;
    for (auto& c : m_children) c->reset();
}

// =========================================================
// SELECTOR
// =========================================================
BTSelector::BTSelector(const std::string& name) {
    m_name = name;
}

BTSelector& BTSelector::add(BTNodePtr child) {
    m_children.push_back(std::move(child));
    return *this;
}

BTStatus BTSelector::tick(BTContext& ctx) {
    while (m_current < (int)m_children.size()) {
        BTStatus s = m_children[m_current]->tick(ctx);
        if (s == BTStatus::Success) {
            m_current = 0;
            return BTStatus::Success;
        }
        if (s == BTStatus::Running) {
            return BTStatus::Running;
        }
        m_current++;
    }
    m_current = 0;
    return BTStatus::Failure;
}

void BTSelector::reset() {
    m_current = 0;
    for (auto& c : m_children) c->reset();
}

// =========================================================
// PARALLEL
// =========================================================
BTParallel::BTParallel(ParallelPolicy policy, int requiredSuccess, const std::string& name)
    : m_policy(policy), m_requiredSuccess(requiredSuccess) {
    m_name = name;
}

BTParallel& BTParallel::add(BTNodePtr child) {
    m_children.push_back(std::move(child));
    m_lastStatus.resize(m_children.size(), BTStatus::Running);
    return *this;
}

BTStatus BTParallel::tick(BTContext& ctx) {
    int successes = 0;
    int failures = 0;
    int running = 0;

    for (size_t i = 0; i < m_children.size(); i++) {
        BTStatus s = m_children[i]->tick(ctx);
        m_lastStatus[i] = s;

        if (s == BTStatus::Success) successes++;
        else if (s == BTStatus::Failure) failures++;
        else running++;
    }

    switch (m_policy) {
        case ParallelPolicy::RequireAll:
            if (successes == (int)m_children.size()) return BTStatus::Success;
            if (failures > 0) return BTStatus::Failure;
            break;

        case ParallelPolicy::RequireOne:
            if (successes > 0) return BTStatus::Success;
            if (running == 0 && successes == 0) return BTStatus::Failure;
            break;

        case ParallelPolicy::RequireNone:
            if (failures == 0) return BTStatus::Success;
            break;

        case ParallelPolicy::Dynamic:
            if (m_requiredSuccess > 0 && successes >= m_requiredSuccess) return BTStatus::Success;
            if (failures > (int)m_children.size() - m_requiredSuccess) return BTStatus::Failure;
            break;
    }

    return BTStatus::Running;
}

void BTParallel::reset() {
    for (auto& c : m_children) c->reset();
    m_lastStatus.assign(m_children.size(), BTStatus::Running);
}

// =========================================================
// INVERTER
// =========================================================
BTInverter::BTInverter(BTNodePtr child, const std::string& name)
    : m_child(std::move(child)) {
    m_name = name;
}

BTStatus BTInverter::tick(BTContext& ctx) {
    BTStatus s = m_child->tick(ctx);
    if (s == BTStatus::Success) return BTStatus::Failure;
    if (s == BTStatus::Failure) return BTStatus::Success;
    return BTStatus::Running;
}

void BTInverter::reset() {
    m_child->reset();
}

// =========================================================
// REPEATER
// =========================================================
BTRepeater::BTRepeater(BTNodePtr child, int times, const std::string& name)
    : m_child(std::move(child)), m_times(times) {
    m_name = name;
}

BTStatus BTRepeater::tick(BTContext& ctx) {
    if (!m_child) return BTStatus::Failure;
    if (m_times == 0) return BTStatus::Success;

    while (m_times < 0 || m_count < m_times) {
        BTStatus s = m_child->tick(ctx);
        if (s == BTStatus::Running) return BTStatus::Running;
        m_child->reset();
        if (m_times < 0) {
            return (s == BTStatus::Failure) ? BTStatus::Failure : BTStatus::Running;
        }
        m_count++;
    }
    m_count = 0;
    return BTStatus::Success;
}

void BTRepeater::reset() {
    m_count = 0;
    m_child->reset();
}

// =========================================================
// SUCCEEDER
// =========================================================
BTSucceeder::BTSucceeder(BTNodePtr child, const std::string& name)
    : m_child(std::move(child)) {
    m_name = name;
}

BTStatus BTSucceeder::tick(BTContext& ctx) {
    m_child->tick(ctx);
    return BTStatus::Success;
}

void BTSucceeder::reset() {
    m_child->reset();
}

// =========================================================
// FAILER
// =========================================================
BTFailer::BTFailer(BTNodePtr child, const std::string& name)
    : m_child(std::move(child)) {
    m_name = name;
}

BTStatus BTFailer::tick(BTContext& ctx) {
    m_child->tick(ctx);
    return BTStatus::Failure;
}

void BTFailer::reset() {
    m_child->reset();
}

// =========================================================
// COOLDOWN
// =========================================================
BTCooldown::BTCooldown(BTNodePtr child, float cooldown, const std::string& name)
    : m_child(std::move(child)), m_cooldown(cooldown) {
    m_name = name;
    m_elapsed = cooldown; // commence prêt
}

BTStatus BTCooldown::tick(BTContext& ctx) {
    m_elapsed += ctx.deltaTime;
    if (m_elapsed < m_cooldown) return BTStatus::Failure;

    BTStatus s = m_child->tick(ctx);
    if (s != BTStatus::Running) m_elapsed = 0.f;
    return s;
}

void BTCooldown::reset() {
    m_elapsed = m_cooldown;
    m_child->reset();
}

// =========================================================
// DELAY
// =========================================================
BTDelay::BTDelay(BTNodePtr child, float delay, const std::string& name)
    : m_child(std::move(child)), m_delay(delay) {
    m_name = name;
}

BTStatus BTDelay::tick(BTContext& ctx) {
    if (!m_started) {
        m_elapsed = 0.f;
        m_started = true;
    }

    m_elapsed += ctx.deltaTime;
    if (m_elapsed < m_delay) return BTStatus::Running;

    BTStatus s = m_child->tick(ctx);
    if (s != BTStatus::Running) m_started = false;
    return s;
}

void BTDelay::reset() {
    m_elapsed = 0.f;
    m_started = false;
    m_child->reset();
}

// =========================================================
// UNTIL FAIL
// =========================================================
BTUntilFail::BTUntilFail(BTNodePtr child, const std::string& name)
    : m_child(std::move(child)) {
    m_name = name;
}

BTStatus BTUntilFail::tick(BTContext& ctx) {
    BTStatus s = m_child->tick(ctx);
    if (s == BTStatus::Failure) {
        m_child->reset();
        return BTStatus::Success;
    }
    if (s == BTStatus::Running) return BTStatus::Running;
    return BTStatus::Running; // Continue tant que ce n'est pas Failure
}

void BTUntilFail::reset() {
    m_child->reset();
}

// =========================================================
// UNTIL SUCCESS
// =========================================================
BTUntilSuccess::BTUntilSuccess(BTNodePtr child, const std::string& name)
    : m_child(std::move(child)) {
    m_name = name;
}

BTStatus BTUntilSuccess::tick(BTContext& ctx) {
    BTStatus s = m_child->tick(ctx);
    if (s == BTStatus::Success) {
        m_child->reset();
        return BTStatus::Success;
    }
    if (s == BTStatus::Running) return BTStatus::Running;
    return BTStatus::Running; // Continue tant que ce n'est pas Success
}

void BTUntilSuccess::reset() {
    m_child->reset();
}

// =========================================================
// LIMIT
// =========================================================
BTLimit::BTLimit(BTNodePtr child, int maxExecutions, const std::string& name)
    : m_child(std::move(child)), m_maxExecutions(maxExecutions) {
    m_name = name;
}

BTStatus BTLimit::tick(BTContext& ctx) {
    if (m_executionCount >= m_maxExecutions) return BTStatus::Failure;

    BTStatus s = m_child->tick(ctx);
    if (s != BTStatus::Running) {
        m_executionCount++;
        if (s == BTStatus::Success) return BTStatus::Success;
    }
    return s;
}

void BTLimit::reset() {
    m_executionCount = 0;
    m_child->reset();
}

// =========================================================
// ACTION
// =========================================================
BTAction::BTAction(const std::string& name, ActionFunc func)
    : m_func(func) {
    m_name = name;
}

BTStatus BTAction::tick(BTContext& ctx) {
    if (!m_func) return BTStatus::Failure;
    return m_func(ctx);
}

// =========================================================
// CONDITION
// =========================================================
BTCondition::BTCondition(const std::string& name, CondFunc func)
    : m_func(func) {
    m_name = name;
}

BTStatus BTCondition::tick(BTContext& ctx) {
    if (!m_func) return BTStatus::Failure;
    return m_func(ctx) ? BTStatus::Success : BTStatus::Failure;
}

// =========================================================
// WAIT
// =========================================================
BTWait::BTWait(float duration, const std::string& name)
    : m_duration(duration) {
    m_name = name;
}

BTStatus BTWait::tick(BTContext& ctx) {
    m_elapsed += ctx.deltaTime;
    if (m_elapsed >= m_duration) {
        m_elapsed = 0.f;
        return BTStatus::Success;
    }
    return BTStatus::Running;
}

void BTWait::reset() {
    m_elapsed = 0.f;
}

// =========================================================
// WAIT RANDOM
// =========================================================
BTWaitRandom::BTWaitRandom(float minDuration, float maxDuration, const std::string& name)
    : m_minDuration(minDuration), m_maxDuration(maxDuration),
      m_rng(std::chrono::steady_clock::now().time_since_epoch().count()) {
    m_name = name;
    reset();
}

BTStatus BTWaitRandom::tick(BTContext& ctx) {
    m_elapsed += ctx.deltaTime;
    if (m_elapsed >= m_targetDuration) {
        reset();
        return BTStatus::Success;
    }
    return BTStatus::Running;
}

void BTWaitRandom::reset() {
    m_elapsed = 0.f;
    std::uniform_real_distribution<float> dist(m_minDuration, m_maxDuration);
    m_targetDuration = dist(m_rng);
}

// =========================================================
// LOG
// =========================================================
BTLog::BTLog(const std::string& message, const std::string& name)
    : m_message(message) {
    m_name = name;
}

BTStatus BTLog::tick(BTContext& ctx) {
    std::cout << "[BT] " << m_message << std::endl;
    return BTStatus::Success;
}

// =========================================================
// SET BLACKBOARD
// =========================================================
BTSetBlackboard::BTSetBlackboard(const std::string& key, const std::string& value, const std::string& name)
    : m_key(key), m_value(value) {
    m_name = name;
}

BTStatus BTSetBlackboard::tick(BTContext& ctx) {
    ctx.blackboard.set(m_key, m_value);
    return BTStatus::Success;
}

// =========================================================
// CHECK BLACKBOARD
// =========================================================
BTCheckBlackboard::BTCheckBlackboard(const std::string& key, const std::string& expectedValue, const std::string& name)
    : m_key(key), m_expectedValue(expectedValue) {
    m_name = name;
}

BTStatus BTCheckBlackboard::tick(BTContext& ctx) {
    std::string value = ctx.blackboard.get<std::string>(m_key, "");
    return (value == m_expectedValue) ? BTStatus::Success : BTStatus::Failure;
}

// =========================================================
// BEHAVIOR TREE
// =========================================================
void BehaviorTree::setRoot(BTNodePtr root) {
    m_root = std::move(root);
}

BTStatus BehaviorTree::tick(float dt) {
    m_context.deltaTime = dt;
    m_context.tickCount++;
    return tick(m_context);
}

BTStatus BehaviorTree::tick(BTContext& ctx) {
    if (!m_root) return BTStatus::Failure;
    return m_root->tick(ctx);
}

void BehaviorTree::reset() {
    if (m_root) m_root->reset();
    m_context.reset();
}

// =========================================================
// BUILDER
// =========================================================
void BTBuilder::pushChild(BTNodePtr node) {
    if (m_stack.empty()) {
        m_root = std::move(node);
    } else {
        m_stack.back().children.push_back(std::move(node));
    }
}

BTBuilder& BTBuilder::sequence(const std::string& name) {
    BuildNode bn;
    bn.type = "sequence";
    bn.name = name;
    bn.node = nullptr;
    m_stack.push_back(std::move(bn));
    return *this;
}

BTBuilder& BTBuilder::selector(const std::string& name) {
    BuildNode bn;
    bn.type = "selector";
    bn.name = name;
    bn.node = nullptr;
    m_stack.push_back(std::move(bn));
    return *this;
}

BTBuilder& BTBuilder::parallel(ParallelPolicy policy, int requiredSuccess, const std::string& name) {
    BuildNode bn;
    bn.type = "parallel";
    bn.name = name;
    bn.parallelPolicy = policy;
    bn.parallelRequired = requiredSuccess;
    bn.node = nullptr;
    m_stack.push_back(std::move(bn));
    return *this;
}

BTBuilder& BTBuilder::inverter(const std::string& name) {
    BuildNode bn;
    bn.type = "inverter";
    bn.name = name;
    bn.node = nullptr;
    m_stack.push_back(std::move(bn));
    return *this;
}

BTBuilder& BTBuilder::repeater(int times, const std::string& name) {
    BuildNode bn;
    bn.type = "repeater";
    bn.name = name;
    bn.repeaterTimes = times;
    bn.node = nullptr;
    m_stack.push_back(std::move(bn));
    return *this;
}

BTBuilder& BTBuilder::succeeder(const std::string& name) {
    BuildNode bn;
    bn.type = "succeeder";
    bn.name = name;
    bn.node = nullptr;
    m_stack.push_back(std::move(bn));
    return *this;
}

BTBuilder& BTBuilder::failer(const std::string& name) {
    BuildNode bn;
    bn.type = "failer";
    bn.name = name;
    bn.node = nullptr;
    m_stack.push_back(std::move(bn));
    return *this;
}

BTBuilder& BTBuilder::cooldown(float seconds, const std::string& name) {
    BuildNode bn;
    bn.type = "cooldown";
    bn.name = name;
    bn.cooldownTime = seconds;
    bn.node = nullptr;
    m_stack.push_back(std::move(bn));
    return *this;
}

BTBuilder& BTBuilder::delay(float seconds, const std::string& name) {
    BuildNode bn;
    bn.type = "delay";
    bn.name = name;
    bn.delayTime = seconds;
    bn.node = nullptr;
    m_stack.push_back(std::move(bn));
    return *this;
}

BTBuilder& BTBuilder::untilFail(const std::string& name) {
    BuildNode bn;
    bn.type = "untilFail";
    bn.name = name;
    bn.node = nullptr;
    m_stack.push_back(std::move(bn));
    return *this;
}

BTBuilder& BTBuilder::untilSuccess(const std::string& name) {
    BuildNode bn;
    bn.type = "untilSuccess";
    bn.name = name;
    bn.node = nullptr;
    m_stack.push_back(std::move(bn));
    return *this;
}

BTBuilder& BTBuilder::limit(int maxExecutions, const std::string& name) {
    BuildNode bn;
    bn.type = "limit";
    bn.name = name;
    bn.limitMax = maxExecutions;
    bn.node = nullptr;
    m_stack.push_back(std::move(bn));
    return *this;
}

BTBuilder& BTBuilder::action(const std::string& name, BTAction::ActionFunc func) {
    auto node = std::make_unique<BTAction>(name, func);
    pushChild(std::move(node));
    return *this;
}

BTBuilder& BTBuilder::condition(const std::string& name, BTCondition::CondFunc func) {
    auto node = std::make_unique<BTCondition>(name, func);
    pushChild(std::move(node));
    return *this;
}

BTBuilder& BTBuilder::wait(float duration) {
    auto node = std::make_unique<BTWait>(duration);
    pushChild(std::move(node));
    return *this;
}

BTBuilder& BTBuilder::waitRandom(float minDuration, float maxDuration) {
    auto node = std::make_unique<BTWaitRandom>(minDuration, maxDuration);
    pushChild(std::move(node));
    return *this;
}

BTBuilder& BTBuilder::log(const std::string& message) {
    auto node = std::make_unique<BTLog>(message);
    pushChild(std::move(node));
    return *this;
}

BTBuilder& BTBuilder::setBlackboard(const std::string& key, const std::string& value) {
    auto node = std::make_unique<BTSetBlackboard>(key, value);
    pushChild(std::move(node));
    return *this;
}

BTBuilder& BTBuilder::checkBlackboard(const std::string& key, const std::string& expectedValue) {
    auto node = std::make_unique<BTCheckBlackboard>(key, expectedValue);
    pushChild(std::move(node));
    return *this;
}

BTBuilder& BTBuilder::end() {
    if (m_stack.empty()) return *this;

    BuildNode bn = std::move(m_stack.back());
    m_stack.pop_back();

    BTNodePtr finished;

    if (bn.type == "sequence") {
        auto seq = std::make_unique<BTSequence>(bn.name.empty() ? "Sequence" : bn.name);
        for (auto& c : bn.children) seq->add(std::move(c));
        finished = std::move(seq);
    }
    else if (bn.type == "selector") {
        auto sel = std::make_unique<BTSelector>(bn.name.empty() ? "Selector" : bn.name);
        for (auto& c : bn.children) sel->add(std::move(c));
        finished = std::move(sel);
    }
    else if (bn.type == "parallel") {
        auto par = std::make_unique<BTParallel>(bn.parallelPolicy, bn.parallelRequired, bn.name.empty() ? "Parallel" : bn.name);
        for (auto& c : bn.children) par->add(std::move(c));
        finished = std::move(par);
    }
    else if (bn.type == "inverter" && !bn.children.empty()) {
        finished = std::make_unique<BTInverter>(std::move(bn.children[0]), bn.name.empty() ? "Inverter" : bn.name);
    }
    else if (bn.type == "repeater" && !bn.children.empty()) {
        finished = std::make_unique<BTRepeater>(std::move(bn.children[0]), bn.repeaterTimes, bn.name.empty() ? "Repeater" : bn.name);
    }
    else if (bn.type == "succeeder" && !bn.children.empty()) {
        finished = std::make_unique<BTSucceeder>(std::move(bn.children[0]), bn.name.empty() ? "Succeeder" : bn.name);
    }
    else if (bn.type == "failer" && !bn.children.empty()) {
        finished = std::make_unique<BTFailer>(std::move(bn.children[0]), bn.name.empty() ? "Failer" : bn.name);
    }
    else if (bn.type == "cooldown" && !bn.children.empty()) {
        finished = std::make_unique<BTCooldown>(std::move(bn.children[0]), bn.cooldownTime, bn.name.empty() ? "Cooldown" : bn.name);
    }
    else if (bn.type == "delay" && !bn.children.empty()) {
        finished = std::make_unique<BTDelay>(std::move(bn.children[0]), bn.delayTime, bn.name.empty() ? "Delay" : bn.name);
    }
    else if (bn.type == "untilFail" && !bn.children.empty()) {
        finished = std::make_unique<BTUntilFail>(std::move(bn.children[0]), bn.name.empty() ? "UntilFail" : bn.name);
    }
    else if (bn.type == "untilSuccess" && !bn.children.empty()) {
        finished = std::make_unique<BTUntilSuccess>(std::move(bn.children[0]), bn.name.empty() ? "UntilSuccess" : bn.name);
    }
    else if (bn.type == "limit" && !bn.children.empty()) {
        finished = std::make_unique<BTLimit>(std::move(bn.children[0]), bn.limitMax, bn.name.empty() ? "Limit" : bn.name);
    }

    if (!finished) return *this;

    if (m_stack.empty()) {
        m_root = std::move(finished);
    } else {
        m_stack.back().children.push_back(std::move(finished));
    }

    return *this;
}

BTNodePtr BTBuilder::build() {
    return std::move(m_root);
}

} // namespace win