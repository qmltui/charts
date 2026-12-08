/** @param {Runner} app */
function main(app) {
    app.waitForText("API Latency (Braille)");
    app.marker("Cartesian Braille");
    app.sleep(700);

    app.press("l");
    app.sleep(1000);
    app.press("l");

    app.press("m");
    app.marker("HalfBlock Mode");
    app.sleep(700);

    app.press("2");
    app.marker("Bars and Combo");
    app.sleep(800);
    app.press("b");
    app.sleep(700);

    app.press("3");
    app.marker("Heatmap");
    app.sleep(700);
    app.press("c");
    app.sleep(500);
    app.press("m");
    app.sleep(700);

    app.press("4");
    app.marker("Gauges");
    app.sleep(700);
    app.press("+");
    app.sleep(400);
    app.press("+");
    app.sleep(700);

    app.stopRecording();
}
