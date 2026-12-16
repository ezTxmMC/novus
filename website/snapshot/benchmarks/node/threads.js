const { Worker, isMainThread, parentPort, workerData } = require("worker_threads");

if (isMainThread) {
    const chunk = 25000000;
    const workers = [];
    for (let w = 0; w < 4; w++) {
        workers.push(new Promise((resolve, reject) => {
            const worker = new Worker(__filename, { workerData: { start: w * chunk, count: chunk } });
            worker.on("message", resolve);
            worker.on("error", reject);
        }));
    }
    Promise.all(workers).then((parts) => {
        console.log(parts[0] + parts[1] + parts[2] + parts[3]);
    });
} else {
    const { start, count } = workerData;
    let acc = 0;
    const stop = start + count;
    for (let i = start; i < stop; i++) {
        acc += (i * 31 + 7) % 997;
    }
    parentPort.postMessage(acc);
}
