const fs = require("fs"), path = require("path"), { execSync } = require("child_process");
const USER = "C:\\Users\\dinht";
const catalogPath = path.join(USER, ".codex", "model-catalog.local.json");
const builderDir = path.join(USER, "Desktop", "codex-ar-builder");
const tplPath = path.join(builderDir, "installer.template.cpp");
const outCpp = path.join(builderDir, "installer.cpp");
const outExe = path.join(USER, "Desktop", "Install-Codex-AgentRouter.exe");
let catalog = fs.readFileSync(catalogPath, "utf8"); // read-only, keep verbatim
if (catalog.includes(')RAW"')) throw new Error("catalog contains terminator");
catalog = catalog.replace(/\r\n/g, "\n");
const tpl = fs.readFileSync(tplPath, "utf8");
if (!tpl.includes("__EMBEDDED_CATALOG__")) throw new Error("template marker missing");
const src = tpl.split("__EMBEDDED_CATALOG__").join(catalog);
fs.writeFileSync(outCpp, src, "utf8");
console.log("wrote", outCpp, src.length, "bytes; catalog", catalog.length);
const gpp = "C:\\ProgramData\\mingw64\\mingw64\\bin\\g++.exe";
const windres = "C:\\ProgramData\\mingw64\\mingw64\\bin\\windres.exe";
const rcPath = path.join(builderDir, "version.rc");
const resObj = path.join(builderDir, "version.res");
if (fs.existsSync(rcPath)) {
  execSync(`"${windres}" -O coff -o "${resObj}" "${rcPath}"`, { stdio: "inherit" });
}
execSync(`"${gpp}" -O2 -std=c++17 -static -static-libgcc -static-libstdc++ -o "${outExe}" "${outCpp}" "${resObj}" -ladvapi32 -lshell32 -lole32 -luuid -lshlwapi`, { stdio: "inherit" });
console.log("built", outExe, fs.statSync(outExe).size);
