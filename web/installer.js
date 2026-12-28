// The packaging task supplies ESPLoader, Transport and images.
const el = id => document.getElementById(id);
const supported = window.isSecureContext && !!navigator.serial;
const idle = supported ? "シリアルモニターを閉じてから接続してください。" :
  "Web Serialが利用できません。PC版ChromeかEdgeで、保存したHTMLまたはHTTPSのページを開いてください。";
const filters = [{ usbVendorId: 0x303a, usbProductId: 0x1001 }];
const bytes = base64 => Uint8Array.from(atob(base64), c => c.charCodeAt(0));
const sleep = ms => new Promise(resolve => setTimeout(resolve, ms));
let connection;
let busy = false;

function status(message, state = "") {
  el("status").textContent = message;
  el("status").dataset.state = state;
}

function progress(message, fraction) {
  const percent = Math.floor(fraction * 100);
  el("progress").hidden = false;
  el("progress").value = percent;
  status(message + "  " + percent + "%");
}

function log(text) {
  el("details").hidden = false;
  el("log").textContent = (el("log").textContent + text).slice(-6000);
  el("log").scrollTop = el("log").scrollHeight;
}

function controls() {
  el("connect").hidden = !!connection;
  for (const id of ["backup", "flash", "disconnect"]) el(id).hidden = !connection;
  for (const control of document.querySelectorAll("button, input")) control.disabled = busy;
  el("ruby").disabled = busy || !!connection;
  el("connect").disabled = busy || !supported || !images.length;
  el("upload").disabled = busy || !supported || !el("file").files.length;
}

function action(id, fn) {
  el(id).onclick = async () => {
    if (busy) return;
    busy = true;
    controls();
    el("progress").hidden = true;
    try {
      await fn();
    } catch (error) {
      if (error.name === "NotFoundError") {
        status("ポート選択をキャンセルしました。");
      } else {
        log("\n" + error.message + "\n");
        status(error.message + (id === "upload" ? " 空の $> に戻してから再試行してください。" :
          " USB接続とダウンロードモードを確認してから再接続してください。"), "error");
      }
      await closeConnection();
    } finally {
      busy = false;
      controls();
    }
  };
}

async function closeConnection() {
  const current = connection;
  connection = null;
  if (!current) return;
  try { await current.transport.disconnect(); }
  catch (error) { log(error.message + "\n"); }
}

async function restart() {
  try {
    const { loader } = connection;
    await loader.chip.watchdogReset(loader);
    return "画面が切り替わらない場合は、Tab5の電源を入れ直してください。";
  } catch (error) {
    log(error.message + "\n");
    return "自動再起動を確認できませんでした。Tab5の電源を入れ直してください。";
  } finally {
    await closeConnection();
  }
}

async function checkDevice(loader) {
  if (loader.chip.CHIP_NAME !== "ESP32-P4") throw Error("ESP32-P4以外の機器です。");
  const security = await loader.getSecurityInfo();
  if (loader.secureDownloadMode || security.parsedFlags.SECURE_BOOT_EN || security.flashCryptCnt !== 0) {
    throw Error("保護設定のある端末には対応していません。");
  }
  const rev = await loader.chip.getChipRevision(loader);
  if (!Number.isInteger(rev) || rev < 0 || rev >= 200) throw Error("非対応のESP32-P4リビジョンです。");
  const size = await loader.detectFlashSize();
  if (size !== "16MB") throw Error("16 MBのフラッシュを確認できません。");
  const mac = await loader.chip.readMac(loader);
  return { mac, description: "ESP32-P4 v" + Math.floor(rev / 100) + "." + rev % 100 + " ・ 16 MB ・ " + mac };
}

action("connect", async () => {
  el("log").textContent = "";
  const port = await navigator.serial.requestPort({ filters });
  const transport = new Transport(port);
  const terminal = { clean() {}, write: log, writeLine: line => log(line + "\n") };
  const loader = new ESPLoader({ transport, terminal, baudrate: 115200 });
  connection = { loader, transport, port };
  status("Tab5を確認しています…");
  await loader.main();
  Object.assign(connection, await checkDevice(loader));
  status("接続中  " + connection.description, "success");
});

action("disconnect", async () => status("切断しました。" + await restart()));

action("backup", async () => {
  const { loader, mac, description } = connection;
  const size = 16 * 1024 * 1024;
  const chunk = 256 * 1024;
  const parts = [];
  for (let offset = 0; offset < size; offset += chunk) {
    parts.push(await loader.readFlash(offset, chunk, (_, read) =>
      progress("バックアップを読み取り中", (offset + read) / size)));
  }
  const link = document.createElement("a");
  link.href = URL.createObjectURL(new Blob(parts, { type: "application/octet-stream" }));
  link.download = "tab5-" + mac.replaceAll(":", "") + "-" + Date.now() + ".bin";
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 60000);
  status("バックアップの保存を開始しました。保存完了を確認してください。 " + description, "success");
});

async function checkedImages() {
  const files = [];
  for (const image of images) {
    const data = bytes(image.data);
    const digest = new Uint8Array(await crypto.subtle.digest("SHA-256", data));
    const hex = Array.from(digest, b => b.toString(16).padStart(2, "0")).join("");
    if (hex !== image.sha256) throw Error("ファームウェアが破損しています。HTMLを再取得してください。");
    files.push({ address: image.address, data });
  }
  return files;
}

action("flash", async () => {
  const { loader, description } = connection;
  if (!confirm(description + "\n選択した機器がM5Stack Tab5であることを確認してください。\n既存のファームウェアをR2P2で置き換えますか？")) return;
  status("ファームウェアを検証中…");
  const fileArray = await checkedImages();
  const names = ["ブートローダー", "パーティションテーブル", "R2P2"];
  const size = fileArray.reduce((sum, file) => sum + file.data.length, 0);
  await loader.writeFlash({
    fileArray, flashSize: "keep", flashMode: "keep", flashFreq: "keep",
    eraseAll: false, compress: true,
    reportProgress(index, written, total) {
      const previous = fileArray.slice(0, index).reduce((sum, file) => sum + file.data.length, 0);
      progress(names[index] + (written === total ? "を検証中" : "を書き込み中"), (previous + written) / size);
    }
  });
  status("書き込みと検証が完了しました。再起動中…");
  status("書き込みと検証が完了しました。" + await restart(), "success");
});

// Follow scripts/upload.py. Wait for a CRC match before opening the destination.
function crc32(data) {
  let crc = -1;
  for (const byte of data) {
    crc ^= byte;
    for (let i = 0; i < 8; i++) crc = (crc >>> 1) ^ ((crc & 1) ? 0xedb88320 : 0);
  }
  return ~crc >>> 0;
}

async function transfer(port, name, data) {
  await port.open({ baudRate: 115200 });
  const reader = port.readable.getReader();
  const writer = port.writable.getWriter();
  const send = text => writer.write(new TextEncoder().encode(text + "\r"));
  let buffer = "";
  async function waitFor(marker) {
    const timer = setTimeout(() => reader.cancel().catch(() => {}), 10000);
    try {
      while (!buffer.includes(marker)) {
        const { done, value } = await reader.read();
        if (done) throw Error("R2P2から応答がありません。");
        buffer = (buffer + new TextDecoder().decode(value)).replaceAll("\r", "").slice(-4096);
      }
      buffer = buffer.slice(buffer.indexOf(marker) + marker.length);
    } finally {
      clearTimeout(timer);
    }
  }
  try {
    await send("irb");
    await waitFor("irb> ");
    await send('s=""; puts :ready; ' + data.length + '.times{s<<STDIN.getch}; CRC.crc32(s)');
    await waitFor("\nready\n");
    for (let i = 0; i < data.length; i += 128) {
      await writer.write(data.subarray(i, i + 128));
      await sleep(25);
      progress("転送中", Math.min(i + 128, data.length) / data.length);
    }
    await waitFor("=> " + crc32(data) + "\n");
    await waitFor("irb> ");
    await send('File.open("/home/' + name + '","w"){|f|f.write(s);f.size}');
    await waitFor("=> " + data.length + "\n");
    await waitFor("irb> ");
    await send("exit");
    await waitFor("$> ");
  } finally {
    writer.releaseLock();
    reader.releaseLock();
    await port.close();
  }
}

action("upload", async () => {
  const file = el("file").files[0];
  if (!file) return;
  el("file").value = "";
  el("target").textContent = "/home/";
  if (!/^[a-zA-Z0-9_-]+\.rb$/.test(file.name)) throw Error("ファイル名には半角英数字、_、- と拡張子 .rb を使用してください。");
  if (file.size === 0 || file.size > 65536) throw Error("ファイルサイズは1バイト〜64 KiBにしてください。");
  const port = await navigator.serial.requestPort({ filters });
  const data = new Uint8Array(await file.arrayBuffer());
  status("R2P2の応答を待っています…");
  await transfer(port, file.name, data);
  status("転送しました。Tab5で ./" + file.name + " を実行してください。", "success");
});

el("file").onchange = () => {
  el("target").textContent = "/home/" + (el("file").files[0]?.name || "");
  el("progress").hidden = true;
  status(idle);
  controls();
};
for (const id of ["firmware", "ruby"]) {
  el(id).onclick = () => {
    for (const mode of ["firmware", "ruby"]) {
      el(mode).setAttribute("aria-pressed", String(mode === id));
      el(mode + "Panel").hidden = mode !== id || (mode === "firmware" && !images.length);
    }
    el("waiting").hidden = id !== "firmware" || !!images.length;
    el("progress").hidden = el("details").hidden = true;
    status(idle);
  };
}
navigator.serial?.addEventListener("disconnect", async event => {
  if (!busy && connection?.port === event.target) {
    await closeConnection();
    status("USB接続が切れました。もう一度接続してください。", "error");
    controls();
  }
});
window.addEventListener("beforeunload", event => {
  if (busy) {
    event.preventDefault();
    event.returnValue = true;
  }
});
if (!images.length) {
  el("firmwarePanel").hidden = true;
  el("waiting").hidden = false;
}
status(idle);
controls();
