#include "InputQueue.h"
#include "SceneCommand.h"
#include "SceneCommandQueue.h"
#include "SceneState.h"
#include "SceneWorker.h"

#include <cstdlib>
#include <cstdint>
#include <iostream>
#include <memory>

#include <atomic>
#include <cassert>
#include <cmath>
#include <mutex>
#include <thread>
#include <unordered_set>
#include <vector>


#define CHECK(condition)                                                   \
    do                                                                     \
    {                                                                      \
        if (!(condition))                                                  \
        {                                                                  \
            std::cerr << "CHECK failed: " #condition                       \
                      << " at " << __FILE__ << ':' << __LINE__ << '\n';    \
            std::abort();                                                  \
        }                                                                  \
    } while (false)

// Test InputQueue:
// TakeAll() drains the queue and returns the events as a deque, so test both ordering and that the queue is empty afterward
void TestInputQueue()
{
    InputQueue queue;

    const InputEvent first{
        WM_KEYDOWN,
        static_cast<WPARAM>('A'),
        0,
        true,   // ctrl
        false,  // shift
        false   // alt
    };

    const InputEvent second{
        WM_KEYUP,
        static_cast<WPARAM>('A'),
        0,
        false,
        true,
        false
    };

    queue.Push(first);
    queue.Push(second);

    const auto events = queue.TakeAll();

    CHECK(events.size() == 2);

    CHECK(events[0].message == first.message);
    CHECK(events[0].wParam == first.wParam);
    CHECK(events[0].lParam == first.lParam);
    CHECK(events[0].ctrl == first.ctrl);
    CHECK(events[0].shift == first.shift);
    CHECK(events[0].alt == first.alt);

    CHECK(events[1].message == second.message);
    CHECK(events[1].wParam == second.wParam);
    CHECK(events[1].ctrl == second.ctrl);
    CHECK(events[1].shift == second.shift);

    CHECK(queue.TakeAll().empty());
}

// Test SceneState:
void TestSceneState()
{
    SceneState state;

    // SceneState's constructor should publish an initial snapshot.
    const auto initial = state.Load();
    CHECK(initial != nullptr);

    auto next = std::make_shared<SceneSnapshot>();
    next->objects.push_back({
        42,
        "Test object",
        { 1.0f, 2.0f, 3.0f }, // Position
        { 4.0f, 5.0f, 6.0f }, // Rotation
        { 1.0f, 1.0f, 1.0f }  // Scale
        });

    state.Publish(next);

    const auto loaded = state.Load();
    CHECK(loaded != nullptr);
    CHECK(loaded->objects.size() == 1);

    if (loaded->objects.size() == 1)
    {
        const auto& object = loaded->objects[0];

        CHECK(object.id == 42);
        CHECK(object.name == "Test object");
        CHECK((object.position == (std::array<float, 3>{ { 1.0f, 2.0f, 3.0f } })));
        CHECK((object.rotation == (std::array<float, 3>{ { 4.0f, 5.0f, 6.0f } })));
        CHECK((object.scale == (std::array<float, 3>{ { 1.0f, 1.0f, 1.0f } })));
    }

    // The state should now return the snapshot that was published.
    CHECK(loaded == next);
}

// Test InputQueue with multiple producers and consumers
void TestInputQueueConcurrentProducersAndConsumers()
{
    constexpr std::uint32_t producerCount = 4;
    constexpr std::uint32_t consumerCount = 3;
    constexpr std::uint32_t eventsPerProducer = 10'000;
    constexpr std::uint32_t totalEvents = producerCount * eventsPerProducer;

    InputQueue queue;
    std::atomic<std::uint32_t> producersRemaining{ producerCount };

    std::mutex collectedMutex;
    std::vector<InputEvent> collected;
    collected.reserve(totalEvents);

    std::vector<std::thread> consumers;
    consumers.reserve(consumerCount);

    for (std::uint32_t i = 0; i < consumerCount; ++i)
    {
        consumers.emplace_back([&]
            {
                for (;;)
                {
                    auto batch = queue.TakeAll();

                    if (!batch.empty())
                    {
                        std::lock_guard<std::mutex> lock(collectedMutex);
                        collected.insert(
                            collected.end(),
                            batch.begin(),
                            batch.end());
                        continue;
                    }

                    if (producersRemaining.load(std::memory_order_acquire) == 0)
                    {
                        // Check once more after observing that every producer
                        // has finished, in case events remain in the queue.
                        batch = queue.TakeAll();

                        if (batch.empty())
                        {
                            break;
                        }

                        std::lock_guard<std::mutex> lock(collectedMutex);
                        collected.insert(
                            collected.end(),
                            batch.begin(),
                            batch.end());
                        continue;
                    }

                    std::this_thread::yield();
                }
            });
    }

    std::vector<std::thread> producers;
    producers.reserve(producerCount);

    for (std::uint32_t producerId = 0; producerId < producerCount; ++producerId)
    {
        producers.emplace_back([&, producerId]
            {
                for (std::uint32_t i = 0; i < eventsPerProducer; ++i)
                {
                    const std::uint32_t id =
                        producerId * eventsPerProducer + i;

                    InputEvent event{
                        WM_APP,
                        static_cast<WPARAM>(id),
                        0,
                        false,
                        false,
                        false
                    };

                    queue.Push(event);
                }

                producersRemaining.fetch_sub(1, std::memory_order_release);
            });
    }

    for (auto& producer : producers)
    {
        producer.join();
    }

    for (auto& consumer : consumers)
    {
        consumer.join();
    }

    CHECK(collected.size() == totalEvents);

    std::vector<unsigned char> seen(totalEvents, 0);

    for (const InputEvent& event : collected)
    {
        CHECK(event.message == WM_APP);

        const auto id = static_cast<std::uint32_t>(event.wParam);
        CHECK(id < totalEvents);
        CHECK(seen[id] == 0);

        seen[id] = 1;
    }

    for (unsigned char wasSeen : seen)
    {
        CHECK(wasSeen == 1);
    }

    CHECK(queue.TakeAll().empty());
}

// Test SceneState with concurrent publishing and loading
void TestSceneStateConcurrentPublishAndLoad()
{
    constexpr int publishCount = 100'000;

    SceneState state;
    std::atomic<bool> publishingFinished{ false };

    std::thread publisher([&]
        {
            for (int i = 0; i < publishCount; ++i)
            {
                auto snapshot = std::make_shared<SceneSnapshot>();
                SceneObjectSnapshot object{};
                object.id = static_cast<std::uint64_t>(i);
                object.rotation[2] = static_cast<float>(i);
                snapshot->objects.push_back(object);

                state.Publish(snapshot);
            }

            publishingFinished.store(true, std::memory_order_release);
        });

    std::thread reader([&]
        {
            do
            {
                const auto snapshot = state.Load();

                CHECK(snapshot != nullptr);

                if (snapshot && !snapshot->objects.empty())
                {
                    CHECK(snapshot->objects.size() == 1);

                    if (snapshot->objects.size() == 1)
                    {
                        const auto& object = snapshot->objects.front();

                        CHECK(object.id < static_cast<std::uint64_t>(publishCount));
                        CHECK(std::isfinite(object.rotation[2]));
                        CHECK(object.rotation[2] >= 0.0f);
                        CHECK(object.rotation[2] < static_cast<float>(publishCount));
                    }
                }
            } while (!publishingFinished.load(std::memory_order_acquire));
        });

    publisher.join();
    reader.join();

    const auto finalSnapshot = state.Load();
    CHECK(finalSnapshot != nullptr);
    
    if (finalSnapshot)
    {
        CHECK(finalSnapshot->objects.size() == 1);

        if (finalSnapshot->objects.size() == 1)
        {
            const auto& object = finalSnapshot->objects.front();
            CHECK(object.id == static_cast<std::uint64_t>(publishCount - 1));
            CHECK(object.rotation[2] == static_cast<float>(publishCount - 1));
        }
    }
}

namespace
{
    SceneCommand MakeTransformCommand(
        std::uint64_t objectId,
        float positionX)
    {
        SceneCommand command{};
        command.type = SceneCommand::Type::SetTransform;
        command.objectId = objectId;
        command.position = { positionX, 2.0f, 3.0f };
        command.rotation = { 0.0f, 0.0f, 0.0f };
        command.scale = { 1.0f, 1.0f, 1.0f };
        return command;
    }

    void TestSceneCommandQueueStartsEmpty()
    {
        SceneCommandQueue queue;

        const auto commands = queue.TakeAll();

        CHECK(commands.empty());
    }

    void TestSceneCommandQueuePreservesOrder()
    {
        SceneCommandQueue queue;

        queue.Push(MakeTransformCommand(10, 1.0f));
        queue.Push(MakeTransformCommand(20, 4.0f));
        queue.Push(MakeTransformCommand(30, 7.0f));

        const auto commands = queue.TakeAll();

        CHECK(commands.size() == 3);
        CHECK(commands[0].objectId == 10);
        CHECK(commands[1].objectId == 20);
        CHECK(commands[2].objectId == 30);
        CHECK(commands[0].position[0] == 1.0f);
        CHECK(commands[1].position[0] == 4.0f);
        CHECK(commands[2].position[0] == 7.0f);
    }

    void TestSceneCommandQueueTakeAllDrainsQueue()
    {
        SceneCommandQueue queue;
        queue.Push(MakeTransformCommand(42, 5.0f));

        const auto firstBatch = queue.TakeAll();
        const auto secondBatch = queue.TakeAll();

        CHECK(firstBatch.size() == 1);
        CHECK(firstBatch[0].objectId == 42);
        CHECK(secondBatch.empty());
    }
}

// Test that applying a SceneCommand to a SceneObjectSnapshot updates the transform correctly
void TestSceneCommandAppliesTransform()
{
    SceneObjectSnapshot object{};
    object.id = 7;
    object.name = "Test object";
    object.position = { 0.0f, 0.0f, 0.0f };
    object.rotation = { 0.0f, 0.0f, 0.0f };
    object.scale = { 1.0f, 1.0f, 1.0f };

    std::vector<SceneObjectSnapshot> objects{ object };
    std::vector<SceneCommand> commands{ MakeSetTransformCommand(
        7,
        { 1.0f, 2.0f, 3.0f },
        { 4.0f, 5.0f, 6.0f },
        { 2.0f, 3.0f, 4.0f })};

    // Create dummy objects to satisfy reference requirements
    SceneState dummyState;
    std::atomic<bool> dummyRunning{ false };
    SceneCommandQueue dummyQueue;

    SceneWorker worker(dummyState, dummyRunning, dummyQueue);
    worker.ApplySceneCommands(objects, commands);

    CHECK(objects.size() == 1);
    CHECK(objects[0].position[0] == 1.0f);
    CHECK(objects[0].position[1] == 2.0f);
    CHECK(objects[0].position[2] == 3.0f);
    CHECK(objects[0].rotation[0] == 4.0f);
    CHECK(objects[0].rotation[1] == 5.0f);
    CHECK(objects[0].rotation[2] == 6.0f);
    CHECK(objects[0].scale[0] == 2.0f);
    CHECK(objects[0].scale[1] == 3.0f);
    CHECK(objects[0].scale[2] == 4.0f);
}

// Test that a SceneCommandQueue can be used to update a SceneObjectSnapshot via a SceneWorker
void TestSceneCommandQueueUpdatesObjectTransform()
{
    SceneState sceneState;
    std::atomic<bool> running{ false };
    SceneCommandQueue commandQueue;
    SceneWorker worker(sceneState, running, commandQueue);

    SceneObjectSnapshot first{};
    first.id = 7;
    first.name = "First object";
    first.position = { -1.0f, 0.0f, 0.0f };
    first.rotation = { 0.0f, 0.0f, 0.0f };
    first.scale = { 1.0f, 1.0f, 1.0f };

    SceneObjectSnapshot second{};
    second.id = 42;
    second.name = "Second object";
    second.position = { 0.0f, 0.0f, 0.0f };
    second.rotation = { 0.0f, 0.0f, 0.0f };
    second.scale = { 1.0f, 1.0f, 1.0f };

    SceneCommand command{};
    command.type = SceneCommand::Type::SetTransform;
    command.objectId = 42;
    command.position = { 1.0f, 2.0f, 3.0f };
    command.rotation = { 4.0f, 5.0f, 6.0f };
    command.scale = { 2.0f, 3.0f, 4.0f };

    commandQueue.Push(command);

    const std::vector<SceneCommand> commands = commandQueue.TakeAll();
    CHECK(commands.size() == 1);
    CHECK(commandQueue.TakeAll().empty());

    std::vector<SceneObjectSnapshot> objects{ first, second };
    worker.ApplySceneCommands(objects, commands);

    CHECK(objects.size() == 2);

    // Object 1 is unchanged.
    CHECK(objects[0].id == 7);
    CHECK((objects[0].position == (std::array<float, 3>{ { -1.0f, 0.0f, 0.0f } })));
    CHECK((objects[0].rotation == (std::array<float, 3>{ { 0.0f, 0.0f, 0.0f } })));
    CHECK((objects[0].scale == (std::array<float, 3>{ { 1.0f, 1.0f, 1.0f } })));

    // The command updates object 2.
    CHECK(objects[1].id == 42);
    CHECK((objects[1].position == (std::array<float, 3>{ { 1.0f, 2.0f, 3.0f } })));
    CHECK((objects[1].rotation == (std::array<float, 3>{ { 4.0f, 5.0f, 6.0f } })));
    CHECK((objects[1].scale == (std::array<float, 3>{ { 2.0f, 3.0f, 4.0f } })));
}

void TestSceneStatePublishesMultipleObjects()
{
    SceneState state;

    auto snapshot = std::make_shared<SceneSnapshot>();

    SceneObjectSnapshot first{};
    first.id = 1;
    first.name = "First";
    first.position = { -0.5f, 0.0f, 0.0f };

    SceneObjectSnapshot second{};
    second.id = 2;
    second.name = "Second";
    second.position = { 0.5f, 0.0f, 0.0f };

    snapshot->objects.push_back(first);
    snapshot->objects.push_back(second);

    state.Publish(snapshot);

    const auto loaded = state.Load();

    CHECK(loaded != nullptr);
    if (!loaded)
        return;

    CHECK(loaded->objects.size() == 2);
    if (loaded->objects.size() != 2)
        return;

    CHECK(loaded->objects[0].id == 1);
    CHECK(loaded->objects[0].position[0] == -0.5f);

    CHECK(loaded->objects[1].id == 2);
    CHECK(loaded->objects[1].position[0] == 0.5f);
}

void TestSceneCommandIgnoresUnknownObjectId()
{
    SceneState sceneState;
    std::atomic<bool> running{ false };
    SceneCommandQueue commandQueue;
    SceneWorker worker(sceneState, running, commandQueue);

    SceneObjectSnapshot object{};
    object.id = 7;
    object.position = { -1.0f, 0.0f, 0.0f };
    object.rotation = { 0.0f, 0.0f, 0.0f };
    object.scale = { 1.0f, 1.0f, 1.0f };

    std::vector<SceneObjectSnapshot> objects{ object };

    SceneCommand command{};
    command.type = SceneCommand::Type::SetTransform;
    command.objectId = 999;
    command.position = { 1.0f, 2.0f, 3.0f };
    command.rotation = { 4.0f, 5.0f, 6.0f };
    command.scale = { 2.0f, 3.0f, 4.0f };

    worker.ApplySceneCommands(objects, { command });

    CHECK(objects.size() == 1);
    CHECK(objects[0].id == 7);
    CHECK((objects[0].position == (std::array<float, 3>{ { -1.0f, 0.0f, 0.0f } })));
    CHECK((objects[0].rotation == (std::array<float, 3>{ { 0.0f, 0.0f, 0.0f } })));
    CHECK((objects[0].scale == (std::array<float, 3>{ { 1.0f, 1.0f, 1.0f } })));
}

void TestSceneCommandBatchUpdatesMultipleObjects()
{
    SceneState sceneState;
    std::atomic<bool> running{ false };
    SceneCommandQueue commandQueue;
    SceneWorker worker(sceneState, running, commandQueue);

    SceneObjectSnapshot first{};
    first.id = 7;

    SceneObjectSnapshot second{};
    second.id = 42;

    std::vector<SceneObjectSnapshot> objects{ first, second };

    const std::vector<SceneCommand> commands{
        MakeTransformCommand(7, -2.0f),
        MakeTransformCommand(42, 3.0f)
    };

    worker.ApplySceneCommands(objects, commands);

    CHECK(objects.size() == 2);
    CHECK(objects[0].id == 7);
    CHECK(objects[0].position[0] == -2.0f);
    CHECK(objects[1].id == 42);
    CHECK(objects[1].position[0] == 3.0f);
}

void TestSceneCommandQueueConcurrentProducersAndConsumer()
{
    constexpr std::uint64_t producerCount = 4;
    constexpr std::uint64_t commandsPerProducer = 10'000;
    constexpr std::uint64_t totalCommands =
        producerCount * commandsPerProducer;

    SceneCommandQueue queue;
    std::atomic<std::uint64_t> producersFinished{ 0 };
    std::unordered_set<std::uint64_t> receivedIds;
    bool duplicateFound = false;

    std::thread consumer([&]
        {
            for (;;)
            {
                const auto batch = queue.TakeAll();

                for (const SceneCommand& command : batch)
                {
                    if (!receivedIds.insert(command.objectId).second)
                        duplicateFound = true;
                }

                const bool allProducersFinished =
                    producersFinished.load(std::memory_order_acquire) == producerCount;

                if (allProducersFinished && batch.empty())
                    break;

                if (batch.empty())
                    std::this_thread::yield();
            }
        });

    std::vector<std::thread> producers;
    producers.reserve(static_cast<std::size_t>(producerCount));

    for (std::uint64_t producer = 0; producer < producerCount; ++producer)
    {
        producers.emplace_back([&, producer]
            {
                for (std::uint64_t i = 0; i < commandsPerProducer; ++i)
                {
                    const std::uint64_t id =
                        producer * commandsPerProducer + i;

                    queue.Push(MakeTransformCommand(
                        id,
                        static_cast<float>(id)));
                }

                producersFinished.fetch_add(1, std::memory_order_release);
            });
    }

    for (std::thread& producer : producers)
        producer.join();

    consumer.join();

    CHECK(!duplicateFound);
    CHECK(receivedIds.size() == static_cast<std::size_t>(totalCommands));

    for (std::uint64_t id = 0; id < totalCommands; ++id)
        CHECK(receivedIds.find(id) != receivedIds.end());
}

void TestAddObjectCommandAppendsObjectWithNextId()
{
    SceneState sceneState;
    std::atomic<bool> running{ false };
    SceneCommandQueue commandQueue;
    SceneWorker worker(sceneState, running, commandQueue);

    SceneObjectSnapshot first{};
    first.id = 7;
    first.name = "First";
    first.position = { -1.0f, 0.0f, 0.0f };
    first.rotation = { 0.0f, 0.0f, 0.0f };
    first.scale = { 1.0f, 1.0f, 1.0f };

    SceneObjectSnapshot second{};
    second.id = 42;
    second.name = "Second";
    second.position = { 1.0f, 0.0f, 0.0f };
    second.rotation = { 0.0f, 0.0f, 0.0f };
    second.scale = { 1.0f, 1.0f, 1.0f };

    std::vector<SceneObjectSnapshot> objects{ first, second };

    const SceneCommand command = MakeAddObjectCommand(
        "Third",
        { 0.0f, 1.0f, 0.0f },
        { 0.0f, 0.0f, 0.5f },
        { 0.5f, 0.5f, 1.0f });

    worker.ApplySceneCommands(objects, { command });

    CHECK(objects.size() == 3);
    if (objects.size() != 3)
        return;

    const SceneObjectSnapshot& added = objects[2];
    CHECK(added.id == 43);
    CHECK(added.name == "Third");
    CHECK(added.position[0] == 0.0f);
    CHECK(added.position[1] == 1.0f);
    CHECK(added.position[2] == 0.0f);
    CHECK(added.rotation[2] == 0.5f);
    CHECK(added.scale[0] == 0.5f);
    CHECK(added.scale[1] == 0.5f);
    CHECK(added.scale[2] == 1.0f);

    // Existing objects remain unchanged.
    CHECK(objects[0].id == 7);
    CHECK(objects[0].name == "First");
    CHECK(objects[1].id == 42);
    CHECK(objects[1].name == "Second");
}

void TestRemoveObjectCommandRemovesMatchingObject()
{
    SceneState sceneState;
    std::atomic<bool> running{ false };
    SceneCommandQueue commandQueue;
    SceneWorker worker(sceneState, running, commandQueue);

    SceneObjectSnapshot first{};
    first.id = 7;
    first.name = "First";

    SceneObjectSnapshot second{};
    second.id = 42;
    second.name = "Second";

    SceneObjectSnapshot third{};
    third.id = 99;
    third.name = "Third";

    std::vector<SceneObjectSnapshot> objects{ first, second, third };

    const SceneCommand command = MakeRemoveObjectCommand(42);
    worker.ApplySceneCommands(objects, { command });

    CHECK(objects.size() == 2);
    if (objects.size() != 2)
        return;

    CHECK(objects[0].id == 7);
    CHECK(objects[0].name == "First");
    CHECK(objects[1].id == 99);
    CHECK(objects[1].name == "Third");
}

void TestAddObjectDoesNotReuseDeletedObjectId()
{
    SceneState sceneState;
    std::atomic<bool> running{ false };
    SceneCommandQueue commandQueue;
    SceneWorker worker(sceneState, running, commandQueue);

    SceneObjectSnapshot first{};
    first.id = 7;
    first.name = "First";

    SceneObjectSnapshot highest{};
    highest.id = 42;
    highest.name = "Highest";

    std::vector<SceneObjectSnapshot> objects{ first, highest };

    // Remove the highest-ID object.
    worker.ApplySceneCommands(
        objects,
        { MakeRemoveObjectCommand(42) });

    CHECK(objects.size() == 1);
    CHECK(objects[0].id == 7);

    // Add an object in a separate command-processing call.
    worker.ApplySceneCommands(
        objects,
        { MakeAddObjectCommand(
            "",
            { 0.0f, 0.0f, 0.0f },
            { 0.0f, 0.0f, 0.0f },
            { 1.0f, 1.0f, 1.0f }) });

    CHECK(objects.size() == 2);
    if (objects.size() != 2)
        return;

    CHECK(objects[1].id == 43);
    CHECK(objects[1].name == "Object 43");
}

void TestSetNameCommandRenamesMatchingObject()
{
    SceneState sceneState;
    std::atomic<bool> running{ false };
    SceneCommandQueue commandQueue;
    SceneWorker worker(sceneState, running, commandQueue);

    SceneObjectSnapshot first{};
    first.id = 7;
    first.name = "First";

    SceneObjectSnapshot second{};
    second.id = 42;
    second.name = "Second";

    std::vector<SceneObjectSnapshot> objects{ first, second };

    worker.ApplySceneCommands(
        objects,
        { MakeSetNameCommand(42, "Renamed") });

    CHECK(objects.size() == 2);
    if (objects.size() != 2)
        return;

    CHECK(objects[0].id == 7);
    CHECK(objects[0].name == "First");

    CHECK(objects[1].id == 42);
    CHECK(objects[1].name == "Renamed");
}

void TestSetNameCommandIgnoresUnknownObjectId()
{
    SceneState sceneState;
    std::atomic<bool> running{ false };
    SceneCommandQueue commandQueue;
    SceneWorker worker(sceneState, running, commandQueue);

    SceneObjectSnapshot first{};
    first.id = 7;
    first.name = "First";

    SceneObjectSnapshot second{};
    second.id = 42;
    second.name = "Second";

    std::vector<SceneObjectSnapshot> objects{ first, second };

    worker.ApplySceneCommands(
        objects,
        { MakeSetNameCommand(999, "Should not be applied") });

    CHECK(objects.size() == 2);
    if (objects.size() != 2)
        return;

    CHECK(objects[0].id == 7);
    CHECK(objects[0].name == "First");
    CHECK(objects[1].id == 42);
    CHECK(objects[1].name == "Second");
}

void RunSceneCommandQueueTests()
{
    TestSceneCommandQueueStartsEmpty();
    TestSceneCommandQueuePreservesOrder();
    TestSceneCommandQueueTakeAllDrainsQueue();
	TestSceneCommandQueueUpdatesObjectTransform();
    TestSceneCommandIgnoresUnknownObjectId();
    TestSceneCommandBatchUpdatesMultipleObjects();
	TestSceneCommandQueueConcurrentProducersAndConsumer();
	TestAddObjectCommandAppendsObjectWithNextId();
	TestRemoveObjectCommandRemovesMatchingObject();
	TestAddObjectDoesNotReuseDeletedObjectId();
	TestSetNameCommandRenamesMatchingObject();
	TestSetNameCommandIgnoresUnknownObjectId();
}

// Entry point for the shared-state tests
int main()
{
    TestInputQueue();
    TestSceneState();

    TestInputQueueConcurrentProducersAndConsumers();
	TestSceneStateConcurrentPublishAndLoad();

	RunSceneCommandQueueTests();

    TestSceneStatePublishesMultipleObjects();

    std::cout << "Shared-state tests passed.\n";
    return 0;
}