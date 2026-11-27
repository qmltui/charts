/** @param {Runner} app */
function main(app) {
    // Tab 0: Cartesian multi-series chart + idle budget check.
    app.waitForText("QmlTui.Charts");
    app.expectText("API Latency (Braille)");
    app.expectText("SLA 50ms");
    app.expectText("p95");
    app.expectText("p50");

    const framesBeforeIdle = app.frameCount();
    app.advanceTime(300);
    if (app.frameCount() !== framesBeforeIdle) {
        throw new Error("Expected zero idle repaints on static Cartesian tab");
    }

    // Toggle HalfBlock render mode, opt-in inspect toggle, and push a sample.
    app.expectText("Inspect:OFF");
    app.press("i");
    app.expectText("Inspect:ON");
    app.press("i");
    app.expectText("Inspect:OFF");
    app.press("m");
    app.expectText("API Latency (HalfBlock)");
    app.press("s");
    app.expectText("API Latency (HalfBlock)");

    // Tab 1: Bars & Combo.
    app.press("2");
    app.expectText("Combo Chart (Grouped)");
    app.expectText("Host Utilization (BarChart)");
    app.expectText("CPU");
    app.press("b");
    app.expectText("Combo Chart (Stacked)");

    // Tab 2: Heatmap.
    app.press("3");
    app.expectText("Latency Heatmap (Viridis");
    app.expectText("HalfBlock");
    app.press("c");
    app.expectText("Plasma");
    app.press("m");
    app.expectText("FullBlock");

    // Tab 3: Gauges.
    app.press("4");
    app.expectText("Vertical Zoned & Bullet Meters");
    app.expectText("Horizontal Segmented & Bullet Gauges");
    app.expectText("CPU Load (Solid)");
    app.expectText("64.0%");
    app.press("+");
    app.expectText("72.0%");

    // Clean quit.
    app.press("q");
}
