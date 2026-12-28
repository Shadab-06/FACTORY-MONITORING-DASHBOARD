// Run from C:\Smart-Factory-Dashboard :  node src/fix-serial.cjs
const fs = require("fs");
const file = "src/App.jsx";
const original = fs.readFileSync(file, "utf8");
let code = original.replace(/\r\n/g, "\n");
let failed = false;

function patch(name, regex, replacement) {
    if (!regex.test(code)) { failed = true; return console.log("NOT FOUND:", name); }
    code = code.replace(regex, replacement);
    console.log("OK:", name);
}

patch("signals", /await port\.open\(\{ baudRate: 115200 \}\);/,
    (m) => `${m}\n      await port.setSignals({ dataTerminalReady: false, requestToSend: false });`);

patch("reader", /const decoder = new TextDecoderStream\(\);[\s\S]*?reader = decoder\.readable\.getReader\(\);/,
    () => `const textDecoder = new TextDecoder();
      reader = port.readable.getReader();`);

patch("read loop", /const \{ value, done \} = await reader\.read\(\);\s*if \(done\) break;\s*if \(!value\) continue;/,
    () => `const { value: bytes, done } = await reader.read();
        if (done) break;
        if (!bytes) continue;
        const value = textDecoder.decode(bytes, { stream: true });`);

if (failed) {
    console.log("App.jsx NOT changed.");
} else {
    fs.writeFileSync("src/App.backup2.jsx", original);
    fs.writeFileSync(file, code);
    console.log("Done. Backup: src/App.backup2.jsx");
}