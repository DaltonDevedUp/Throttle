'use strict';
const vscode=require('vscode'), fs=require('node:fs/promises'), path=require('node:path');
exports.activate=async function(context){
  const here=context.extensionPath;
  const test=path.join(here,'roundtrip.txt'), proof=path.join(here,'proof.json');
  const token=require('node:crypto').randomUUID();
  try {
    await fs.writeFile(test,'Throttle editable fixture\n','utf8');
    const doc=await vscode.workspace.openTextDocument(vscode.Uri.file(test));
    const editor=await vscode.window.showTextDocument(doc,{preview:false,preserveFocus:false});
    const changed=await editor.edit(e=>e.insert(doc.lineAt(0).range.end,' | '+token));
    const saved=await doc.save();
    const disk=await fs.readFile(test,'utf8');
    const active=vscode.window.activeTextEditor?.document.uri.toString()===doc.uri.toString();
    await fs.writeFile(proof,JSON.stringify({ok:changed&&saved&&active&&disk.includes(token),active,changed,saved,token,version:vscode.version,platform:process.platform,arch:process.arch,time:new Date().toISOString()},null,2));
  } catch (err) {
    await fs.writeFile(proof,JSON.stringify({ok:false,error:String(err)}));
  }
};
