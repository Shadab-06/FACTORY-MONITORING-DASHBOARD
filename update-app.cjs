// Run from C:\Smart-Factory-Dashboard :  node update-app.cjs
const fs = require("fs");
const file = "src/App.jsx";
const original = fs.readFileSync(file, "utf8");
let code = original.replace(/\r\n/g, "\n");

function patch(name, done, regex, replacement) {
    if (done.test(code)) return console.log("ALREADY:", name);
    if (!regex.test(code)) return console.log("NOT FOUND:", name);
    code = code.replace(regex, replacement);
    console.log("OK:", name);
}

// remove the temporary console.log
code = code.replace(/^[ \t]*console\.log\("RX:".*\n/gm, "");

patch("parser", /const match = clean\.match/,
    /const colon = clean\.indexOf[\s\S]*?const raw = clean\.slice\(colon \+ 1\)\.trim\(\);/,
    () => `const match = clean.match(/(TEMP|VIB|AX|AY|AZ|J1X|J1Y|J2X|J2Y|J1SW|J2SW|S[1-4]|MODE|ESTOP)\\s*:\\s*(.*)$/i);
    if (!match) return;

    const key = match[1].toUpperCase();
    const raw = match[2].trim();`);

patch("number cleanup", /raw\.replace\(\/\\s\+\/g/,
    /const normalized = raw\.replace\(.*\.trim\(\);/,
    () => `const normalized = raw.replace(/\\s+/g, "");`);

patch("vibration", /Math\.abs\(value - 1\)/,
    /setVibration\(value\);/, "setVibration(Math.abs(value - 1));");

if (/if \(error\?\.name !== "AbortError"/.test(code)) {
    code = code.replace(/if \(error\?\.name !== "AbortError" && error\?\.name !== "NetworkError"\)/g,
        'if (error && error.name !== "AbortError" && error.name !== "NetworkError")');
    console.log("OK: disconnect error");
}

patch("graph", /sensorRef/,
    /useEffect\(\(\) => \{\s*if \(emergencyStop \|\| recovery\) return;[\s\S]*?\[temperature, vibration, emergencyStop, recovery\]\);/,
    () => `const sensorRef = useRef({ temperature, vibration });
  sensorRef.current = { temperature, vibration };

  useEffect(() => {
    if (emergencyStop || recovery) return;
    const interval = setInterval(() => {
      const latest = sensorRef.current;
      setHistory((old) => [...old.slice(-23), { ...latest, time: Date.now() }]);
    }, 1500);
    return () => clearInterval(interval);
  }, [emergencyStop, recovery]);`);

patch("raw state", /const \[rawSerial/,
    /const \[espOnline, setEspOnline\] = useState\(false\);/,
    (m) => `${m}\n  const [rawSerial, setRawSerial] = useState("");`);

patch("raw capture", /setRawSerial\(\(old\)/,
    /buffer \+= value;/,
    (m) => `setRawSerial((old) => (old + value).slice(-500));\n        ${m}`);

patch("raw panel", /RAW SERIAL/,
    /<header className="topbar">/,
    (m) => `<pre style={{ position: "fixed", left: 10, bottom: 10, zIndex: 9999, width: 260, height: 260, overflow: "hidden", margin: 0, padding: 8, background: "#000", color: "#0f0", border: "1px solid #0f0", fontSize: 11, whiteSpace: "pre-wrap", display: "flex", flexDirection: "column", justifyContent: "flex-end" }}>
        {"RAW SERIAL\\n" + rawSerial}
      </pre>

      ${m}`);

fs.writeFileSync("src/App.backup.jsx", original);
fs.writeFileSync(file, code);
console.log("Done. Backup: src/App.backup.jsx");