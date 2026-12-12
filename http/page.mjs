export function laserPage(readout, send) {
    const snapshot = { state: { phase: "offline", reports: {}, widths: [] }, samples: [] };
    const page = readout(new URL(".", import.meta.url), {
        "/": "index.html", "/laser.js": "laser.js", "/laser.css": "laser.css",
    }, "/laser", () => snapshot, ({ type, widthIndex, frequencyKhz, powerPercent, internal }) => {
        if (type === "stop" || type === "refreshWidths") {
            send({ type });
        } else if (type === "mode" && typeof internal === "boolean") {
            send({ type, internal });
        } else if (type === "emit" && Number.isInteger(widthIndex) && widthIndex >= 0 && widthIndex <= 5 &&
            [5, 8, 10].includes(frequencyKhz) && Number.isInteger(powerPercent) && powerPercent >= 0 && powerPercent <= 100) {
            send({ type, widthIndex, frequencyKhz, powerPercent });
        } else {
            throw new Error("激光命令或数值无效");
        }
    });
    return {
        server: page.server,
        close: page.close,
        accept(message) {
            if (message.type === "state") {
                if (message.phase === "connecting") snapshot.samples.length = 0;
                snapshot.state = message;
            } else if (message.type === "sample") {
                snapshot.samples.push(message);
                if (snapshot.samples.length > 300) snapshot.samples.shift();
            }
            page.publish(message);
        },
    };
}
