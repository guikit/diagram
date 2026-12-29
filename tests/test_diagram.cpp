#include "guikit/guikit.hpp"
#include "guikit/diagram.hpp"
#if defined(GUIKIT_HAS_BACKEND_THORVG) && GUIKIT_HAS_BACKEND_THORVG
#include "guikit/backend/thor_canvas.hpp"
#endif
#include "keel/hash_map.h"
#include "keel/keel.h"
#include "keel/math.h"

#if defined(GUIKIT_HAS_BACKEND_THORVG) && GUIKIT_HAS_BACKEND_THORVG
using TestCanvas = guikit::ThorCanvas;
#else
using TestCanvas = guikit::NullCanvas;
#endif

static keel::i32 g_failures = 0;

#define CHECK(cond)                                                                  \
    do {                                                                             \
        if (!(cond)) {                                                               \
            keel::eprintln("[FAIL] {} ({}:{})", #cond, __FILE__, __LINE__);          \
            ++g_failures;                                                            \
        }                                                                            \
    } while (0)

#define CHECK_NEAR(a, b, eps)                                                        \
    do {                                                                             \
        if (keel::abs((a) - (b)) > (eps)) {                                           \
            keel::eprintln("[FAIL] {} ({}) != {} ({}) [{}:{}]",                      \
                           #a, (a), #b, (b), __FILE__, __LINE__);                    \
            ++g_failures;                                                            \
        }                                                                            \
    } while (0)

using namespace guikit;

void TestBpmnEditorWidgetWorkflow() {
    keel::println("  -> TestBpmnEditorWidgetWorkflow");
    Context ui;
    TestCanvas canvas;
    keel::Array<keel::u32> pixels(960 * 600);
    canvas.SetTarget(pixels.data(), 960, 600, 960);

    BpmnDiagram diagram;
    diagram.name = "Unit Test BPMN Process";
    const keel::u32 laneId = diagram.AddLane("Test Pool", "Main Lane", Rect(40.0f, 40.0f, 800.0f, 220.0f));
    const keel::u32 nStart = diagram.AddNode({
        .type = BpmnNodeType::StartEvent,
        .label = "Start",
        .pos = {100.0f, 120.0f},
        .eventDef = BpmnEventDefinition::Message,
        .laneId = laneId
    });
    const keel::u32 nTask = diagram.AddNode({
        .type = BpmnNodeType::Task,
        .label = "Process Order",
        .pos = {220.0f, 106.0f},
        .taskType = BpmnTaskType::Service,
        .laneId = laneId,
        .slaDurationMs = 300.0f
    });
    const keel::u32 nBoundary = diagram.AddNode({
        .type = BpmnNodeType::BoundaryEvent,
        .label = "Timeout",
        .eventDef = BpmnEventDefinition::Timer,
        .attachedToNodeId = nTask,
        .boundaryRatioX = 0.70f,
        .laneId = laneId
    });
    const keel::u32 nEnd = diagram.AddNode({
        .type = BpmnNodeType::EndEvent,
        .label = "Done",
        .pos = {440.0f, 120.0f},
        .laneId = laneId
    });
    const keel::u32 e1 = diagram.AddEdge(nStart, nTask, BpmnFlowType::SequenceFlow);
    const keel::u32 e2 = diagram.AddEdge(nTask, nEnd, BpmnFlowType::DefaultFlow, "OK");
    keel::unused(nBoundary);
    CHECK(e1 != 0);
    CHECK(e2 != 0);
    CHECK(diagram.nodes.size() == 4);
    CHECK(diagram.edges.size() == 2);

    // Verify BoundaryEvent snapped to bottom border of nTask
    const BpmnNode* boundPtr = diagram.FindNode(nBoundary);
    const BpmnNode* taskPtr = diagram.FindNode(nTask);
    CHECK(boundPtr != nullptr);
    CHECK(taskPtr != nullptr);
    CHECK_NEAR(boundPtr->pos.y + boundPtr->size.y * 0.5f, taskPtr->pos.y + taskPtr->size.y, 0.5f);

    bool tokenSim = false;
    BpmnRoutingMode routing = BpmnRoutingMode::Orthogonal;
    keel::u32 selNode = 0;
    BpmnEditorResponse resp{};

    auto renderFrame = [&]() {
        ui.BeginFrame({960.0f, 600.0f});
        resp = guikit::diagram::BpmnEditor(ui, diagram, {
            .routingMode = routing,
            .themePreset = BpmnThemePreset::BpmnIoClassic,
            .tokenSimulation = tokenSim,
            .autoSpawnTokens = true,
            .simulationSpeed = 2.0f,
            .showSlaHeatmap = true,
            .tokenSimulationBinding = tokenSim,
            .routingModeBinding = routing,
            .selectedNodeIdBinding = selNode
        });
        ui.EndFrame(canvas);
    };

    ui.SetCurrentTime(1.0);
    renderFrame();
    renderFrame();
    CHECK(resp.canvasRect.w > 700.0f);
    CHECK(resp.canvasRect.h > 400.0f);

    // Programmatically select nTask via two-way binding and verify response
    selNode = nTask;
    renderFrame();
    CHECK(resp.selectedNodeId == nTask);

    // Enable Token Simulation and step time so autoSpawnTokens spawns a token
    tokenSim = true;
    ui.AdvanceTime(0.05);
    renderFrame();
    CHECK(resp.simulationActive);
    CHECK(resp.activeTokenCount >= 1);

    // Step simulation forward and switch to Bezier routing
    routing = BpmnRoutingMode::Bezier;
    ui.AdvanceTime(0.5);
    renderFrame();
    CHECK(diagram.FindNode(nStart)->tokenExecutionCount >= 1);
}

void TestBpmnRetainedTileCacheAndInvalidation() {
    keel::println("  -> TestBpmnRetainedTileCacheAndInvalidation");
    struct SpyRetainedCanvas final : public NullCanvas, public IRetainedLayerCanvas {
        struct Entry {
            keel::u64 stateHash{0u};
            keel::u32 w{0u};
            keel::u32 h{0u};
        };
        keel::HashMap<keel::u64, Entry> cache;
        keel::u32 worldBakeCount{0u};
        keel::u32 totalBakeCount{0u};
        keel::u32 drawCachedCount{0u};

        IRetainedLayerCanvas* QueryRetainedLayerCanvas() noexcept override { return this; }
        const IRetainedLayerCanvas* QueryRetainedLayerCanvas() const noexcept override { return this; }

        bool IsCachedLayerValid(keel::u64 layerKey, keel::u64 stateHash, Vec2 logicalSize, keel::f32 scale) const noexcept override {
            const auto* e = cache.get(layerKey);
            if (!e) return false;
            const keel::u32 pw = keel::as<keel::u32>(keel::max(1, keel::ceil_i32(logicalSize.x * scale)));
            const keel::u32 ph = keel::as<keel::u32>(keel::max(1, keel::ceil_i32(logicalSize.y * scale)));
            return e->stateHash == stateHash && e->w == pw && e->h == ph;
        }
        bool IsCachedLayerValidScaled(keel::u64 layerKey, keel::u64 stateHash, keel::ValueSink<keel::u32> outBakedPxW, keel::ValueSink<keel::u32> outBakedPxH) const noexcept override {
            const auto* e = cache.get(layerKey);
            if (!e || e->stateHash != stateHash) return false;
            outBakedPxW.set(e->w);
            outBakedPxH.set(e->h);
            return true;
        }
        bool DrawCachedLayer(keel::u64 layerKey, keel::u64 stateHash, Rect destRect) override {
            const auto* e = cache.get(layerKey);
            if (!e || e->stateHash != stateHash) return false;
            const keel::u32 pw = keel::as<keel::u32>(keel::max(1, keel::ceil_i32(destRect.w * GetScale())));
            const keel::u32 ph = keel::as<keel::u32>(keel::max(1, keel::ceil_i32(destRect.h * GetScale())));
            if (e->w != pw || e->h != ph) return false;
            ++drawCachedCount;
            return true;
        }
        bool DrawCachedLayerScaled(keel::u64 layerKey, keel::u64 stateHash, Rect /*destRect*/, keel::f32 /*maxScaleRatio*/) override {
            const auto* e = cache.get(layerKey);
            if (!e || e->stateHash != stateHash) return false;
            ++drawCachedCount;
            return true;
        }
        bool BakeCachedLayer(keel::u64 layerKey, keel::u64 stateHash, Vec2 logicalSize, const DrawList& /*localCommands*/) override {
            Entry e{};
            e.stateHash = stateHash;
            e.w = keel::as<keel::u32>(keel::max(1, keel::ceil_i32(logicalSize.x * GetScale())));
            e.h = keel::as<keel::u32>(keel::max(1, keel::ceil_i32(logicalSize.y * GetScale())));
            cache.put(layerKey, e);
            ++totalBakeCount;
            if (e.w >= 512u && e.h >= 512u) ++worldBakeCount;
            return true;
        }
        void InvalidateCachedLayer(keel::u64 layerKey) noexcept override {
            cache.remove(layerKey);
        }
    };

    Context ui;
    SpyRetainedCanvas spy;
    BpmnDiagram diagram;
    diagram.name = "Tile Cache Test";
    const keel::u32 laneId = diagram.AddLane("Pool", "Lane 1", Rect(0.0f, 0.0f, 600.0f, 220.0f));
    const keel::u32 nStart = diagram.AddNode({.type = BpmnNodeType::StartEvent, .label = "Start", .pos = {60.0f, 90.0f}, .laneId = laneId});
    const keel::u32 nTask = diagram.AddNode({.type = BpmnNodeType::Task, .label = "Review", .pos = {180.0f, 70.0f}, .laneId = laneId});
    const keel::u32 nEnd = diagram.AddNode({.type = BpmnNodeType::EndEvent, .label = "Done", .pos = {380.0f, 90.0f}, .laneId = laneId});
    keel::discard(diagram.AddEdge(nStart, nTask, BpmnFlowType::SequenceFlow));
    keel::discard(diagram.AddEdge(nTask, nEnd, BpmnFlowType::SequenceFlow));

    bool tokenSim = false;
    auto renderFrame = [&]() {
        ui.BeginFrame({960.0f, 600.0f});
        keel::discard(guikit::diagram::BpmnEditor(ui, diagram, {
            .tokenSimulation = tokenSim,
            .autoSpawnTokens = true,
            .simulationSpeed = 2.0f,
            .tokenSimulationBinding = tokenSim
        }));
        ui.EndFrame(spy);
    };

    ui.SetCurrentTime(1.0);
    renderFrame();
    renderFrame();
    renderFrame();
    const keel::u32 baseWorldBakes = spy.worldBakeCount;
    const keel::u32 baseDraws = spy.drawCachedCount;
    CHECK(baseWorldBakes >= 2u);
    CHECK(spy.totalBakeCount >= baseWorldBakes + 2u); // + palette + minimap

    // Moving mouse across node (hover overlay) must trigger 0 world tile bakes
    ui.OnMouseMove({250.0f, 160.0f});
    renderFrame();
    ui.OnMouseMove({450.0f, 160.0f});
    renderFrame();
    CHECK(spy.worldBakeCount == baseWorldBakes);
    CHECK(spy.drawCachedCount > baseDraws);

    // Token simulation ticking must trigger 0 world tile bakes
    tokenSim = true;
    ui.AdvanceTime(0.05);
    renderFrame();
    ui.AdvanceTime(0.25);
    renderFrame();
    CHECK(spy.worldBakeCount == baseWorldBakes);

    // Mutating a node label externally invalidates static world hash and re-bakes tiles
    if (BpmnNode* t = diagram.FindNode(nTask)) {
        t->label = "Updated Review";
    }
    renderFrame();
    CHECK(spy.worldBakeCount > baseWorldBakes);

    // Fractional HiDPI (1.35x) physical-pixel snapped tile/palette/minimap cache hit test
    {
        Context uiHi;
        SpyRetainedCanvas spyHi;
        spyHi.SetScale(1.35f);
        auto renderHi = [&]() {
            uiHi.BeginFrame({960.0f, 600.0f}, 1.35f);
            keel::discard(guikit::diagram::BpmnEditor(uiHi, diagram, {
                .tokenSimulation = false,
                .autoSpawnTokens = false
            }));
            uiHi.EndFrame(spyHi);
        };
        renderHi();
        renderHi();
        renderHi();
        const keel::u32 hiBaseBakes = spyHi.worldBakeCount;
        const keel::u32 hiBaseDraws = spyHi.drawCachedCount;
        CHECK(hiBaseBakes >= 2u);
        uiHi.OnMouseMove({250.0f, 160.0f});
        renderHi();
        uiHi.OnMouseMove({450.0f, 160.0f});
        renderHi();
        CHECK(spyHi.worldBakeCount == hiBaseBakes);
        CHECK(spyHi.drawCachedCount > hiBaseDraws);
    }
}

int main() {
    keel::println("[RUN] Testing GuiKit Diagram module...");
    TestBpmnEditorWidgetWorkflow();
    TestBpmnRetainedTileCacheAndInvalidation();
    if (g_failures == 0) {
        keel::println("[PASS] All GuiKit Diagram tests passed successfully!");
        return 0;
    }
    keel::eprintln("[FAIL] Total failures: {}", g_failures);
    return 1;
}
