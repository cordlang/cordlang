/* Exercise diagnostics without loading VS Code's actual extension host. */
import assert from "node:assert/strict";
import { EventEmitter } from "node:events";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import vm from "node:vm";
import { createRequire } from "node:module";

const require = createRequire(import.meta.url);
const source = fs.readFileSync(new URL("../extension.js", import.meta.url), "utf8");
const tmp = fs.mkdtempSync(path.join(os.tmpdir(),"cordlang-editor-"));
let children = [], published = [];
const fakeVscode = {
  DiagnosticSeverity: { Error: 0, Warning: 1, Information: 2 },
  Range: class { constructor(...positions) { this.positions = positions; } },
  Diagnostic: class { constructor(range,message,severity) { Object.assign(this,{range,message,severity}); } },
  workspace: { getWorkspaceFolder: () => ({uri: {fsPath: tmp}}),
               workspaceFolders: [{uri:{fsPath:tmp}}] }
};
function spawn(_bin, args, options) {
  assert.equal(options.shell, false, "fallback must not shell-expand a file path");
  const child = new EventEmitter();
  child.stdout = new EventEmitter();
  child.stderr = new EventEmitter();
  child.kill = () => child.emit("close", 1);
  child.args = args;
  children.push(child);
  return child;
}
const sandbox = {
  require: (mod) => mod === "vscode" ? fakeVscode :
                    mod === "vscode-languageclient/node" ? {} :
                    mod === "child_process" ? {spawn} : require(mod),
  module: {exports:{}}, process, setTimeout, clearTimeout, Buffer
};
try {
  vm.runInNewContext(source + `
    module.exports.test = {
      diagCheckTarget, runCheckDiagnostics, checkRevision,
      useCollection(c) { diagCollection = c; }
    };
  `, sandbox);
  const t = sandbox.module.exports.test;
  t.useCollection({set(uri, diags) { published.push({uri,diags}); }});
  const file = path.join(tmp, "File & spaces.cord");
  const oldTemp = path.join(tmp, ".~cordlang-diag-File & spaces.cord");
  fs.writeFileSync(oldTemp,"leave-me");
  fs.writeFileSync(file,"old");
  const uri = {scheme:"file",fsPath:file,toString(){return file;}};
  const doc = {uri, languageId:"cordlang", isDirty:true, isClosed:false,
               version:1,lineCount:1,getText(){return 'p "😀"';},
               lineAt(){return {text:'p "😀"'};}};

  const a = t.diagCheckTarget(doc), b = t.diagCheckTarget(doc);
  assert.notEqual(a.checkPath,b.checkPath);
  assert.equal(fs.readFileSync(oldTemp,"utf8"),"leave-me");
  fs.unlinkSync(a.cleanup);
  fs.unlinkSync(b.cleanup);

  t.checkRevision.set(file,1);
  const stale = t.runCheckDiagnostics(doc,1);
  doc.version++;
  t.checkRevision.set(file,2);
  const current = t.runCheckDiagnostics(doc,2);
  function complete(child, list) {
    child.stdout.emit("data",Buffer.from(JSON.stringify(list)));
    child.emit("close",0);
  }
  complete(children[1],[
    {file:children[1].args[2],message:"current 🧪",level:"warning",line:1,col:8},
    {file:"other/" + path.basename(file),message:"wrong module",level:"error",line:1,col:1}
  ]);
  await current;
  complete(children[0],[{file:children[0].args[2],message:"stale",level:"error",line:1,col:1}]);
  await stale;
  assert.equal(published.length,1);
  assert.equal(published[0].diags.length,1);
  assert.equal(published[0].diags[0].message,"current 🧪");
  assert.equal(published[0].diags[0].range.positions[1],5); // UTF16 vs byte column
  assert(!fs.existsSync(children[0].args[2]) && !fs.existsSync(children[1].args[2]));
  assert.equal(fs.readFileSync(oldTemp,"utf8"),"leave-me");
  console.log("PASS: editor fallback temp isolation, stale results, foreign diagnostics");
} finally {
  fs.rmSync(tmp,{recursive:true,force:true});
}
