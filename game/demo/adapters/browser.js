// browser.js — 《橘猫快递》创空间在线 Demo 的浏览器适配层（shared-core）
//
// 职责（只做输入与显示，不含任何游戏逻辑）：
//   1) 从 ./public/catmail.b64 解码 Zig wasm32-wasi reactor 产物，无 imports；
//      先调用 _initialize，再调用导出的 init()。
//   2) 每 33ms 步进一次 step(mask)，mask bit0=A、bit1=B 表示“按下沿”，
//      长按不重复触发（与固件 loop() 里的 isPressed 边沿检测一致）。
//   3) 把 WASM 内存里的 RGB565 帧缓冲画到 <canvas id="screen">（原生 240x135，
//      CSS 等比缩放，关闭画布平滑）。
//   4) #a / #b 按钮 + 键盘 A/B：支持短点触、pointerdown/keydown 只发一次沿、
//      失焦(pointerup/pointercancel/blur/visibilitychange)释放按住状态。
//   5) 成功隐藏 #notice；失败在 #notice 里显示错误文本。
//
// 依赖页面提供：<canvas id="screen">、<button id="a">、<button id="b">、<div id="notice">
// 以及可选 data 属性：<canvas id="screen" data-wasm="./public/catmail.b64">

(function () {
  'use strict';

  var SCR_W = 240;              // 与固件 VIEW_W 一致（横屏）
  var SCR_H = 135;              // 与固件 VIEW_H 一致
  var STEP_MS = 33;             // 与固件 1000/30 帧节流一致
  var WASM_URL = './public/catmail.b64';

  var A_MASK = 1, B_MASK = 2;

  function el(id) { return document.getElementById(id); }

  function fail(msg) {
    var n = el('notice');
    if (n) {
      n.hidden = false;
      n.textContent = msg;
    }
    if (window.console) console.error('[catmail] ' + msg);
  }

  function ok() {
    var n = el('notice');
    if (n) { n.hidden = true; n.textContent = ''; }
  }

  // ---- WASM 线性内存读取（小端 RGB565）----
  function makeReader(memory, pixelsPtr) {
    var view = null;
    function sync() {
      // memory.grow 后旧 buffer 失效，每次取最新视图
      view = new Uint16Array(memory.buffer, pixelsPtr >>> 0, SCR_W * SCR_H);
    }
    sync();
    return {
      readInto: function (u32out) {
        sync();
        // view[i] 是一个 RGB565 像素：5-6-5 扩展到 8-8-8，按小端 RGBA 打包（A=255）
        for (var i = 0; i < u32out.length; ++i) {
          var c = view[i];
          var r = (c >> 11) & 0x1F, g = (c >> 5) & 0x3F, b = c & 0x1F;
          r = (r << 3) | (r >> 2);
          g = (g << 2) | (g >> 4);
          b = (b << 3) | (b >> 2);
          u32out[i] = (255 << 24) | (b << 16) | (g << 8) | r;
        }
      }
    };
  }

  function start(exports) {
    var canvas = el('screen');
    var ctx = canvas.getContext('2d', { alpha: false });
    // 原生分辨率渲染，CSS 负责等比例放大；像素画禁用平滑
    canvas.width = SCR_W;
    canvas.height = SCR_H;
    ctx.imageSmoothingEnabled = false;

    var img = ctx.createImageData(SCR_W, SCR_H);
    var u32 = new Uint32Array(img.data.buffer);

    var memory = exports.memory || (exports.__memory && exports.__memory);
    if (!memory) { fail('WASM 未导出 memory，无法读取帧缓冲'); return; }

    var pixelsPtr = exports.pixels() >>> 0;
    if (!pixelsPtr || pixelsPtr + SCR_W * SCR_H * 2 > memory.buffer.byteLength) {
      fail('pixels() 返回的地址越界（ptr=' + pixelsPtr + '）');
      return;
    }
    var reader = makeReader(memory, pixelsPtr);

    // ---- 启动：reactor 需先手动初始化 WASI 运行时，再跑业务 init ----
    try {
      if (typeof exports._initialize === 'function') exports._initialize();
      else if (typeof exports.wasm32_wasi__initialize === 'function') exports.wasm32_wasi__initialize();
      exports.init();
    } catch (e) {
      fail('WASM 初始化失败：' + (e && e.message ? e.message : e));
      return;
    }

    // ---- 按键：只产生“按下沿”，长按不重复 ----
    var edgeA = false, edgeB = false;
    var heldA = false, heldB = false;

    function press(which) {
      el(which.toLowerCase()).classList.add('held');
      if (which === 'A') { if (!heldA) { heldA = true; edgeA = true; } }
      else { if (!heldB) { heldB = true; edgeB = true; } }
    }
    function release(which) {
      el(which.toLowerCase()).classList.remove('held');
      if (which === 'A') heldA = false; else heldB = false;
    }
    function releaseAll() { release('A'); release('B'); edgeA = edgeB = false; }

    function bindButton(node, which) {
      if (!node) return;
      node.addEventListener('pointerdown', function (ev) {
        if (ev.button !== 0) return;
        ev.preventDefault();
        node.setPointerCapture(ev.pointerId);
        press(which);
      });
      node.addEventListener('click', function (ev) {
        if (ev.detail === 0) { press(which); release(which); }
      });
      var up = function () { release(which); };
      node.addEventListener('pointerup', up);
      node.addEventListener('pointercancel', up);
      node.addEventListener('lostpointercapture', up);
      // 触摸设备上的兼容回退（无 pointer 事件时）
      if (!('onpointerdown' in window)) {
        node.addEventListener('touchstart', function (ev) { ev.preventDefault(); press(which); }, { passive: false });
        node.addEventListener('touchend', up);
        node.addEventListener('mousedown', function (ev) { ev.preventDefault(); press(which); });
        node.addEventListener('mouseup', up);
      }
      node.addEventListener('contextmenu', function (ev) { ev.preventDefault(); });
    }
    bindButton(el('a'), 'A');
    bindButton(el('b'), 'B');

    window.addEventListener('keydown', function (ev) {
      if (ev.repeat || ev.ctrlKey || ev.metaKey || ev.altKey) return;
      var k = (ev.key || '').toLowerCase();
      if (k === 'a') { ev.preventDefault(); press('A'); }
      else if (k === 'b') { ev.preventDefault(); press('B'); }
    });
    window.addEventListener('keyup', function (ev) {
      var k = (ev.key || '').toLowerCase();
      if (k === 'a') release('A');
      else if (k === 'b') release('B');
    });
    // 失焦/切后台：松开按住状态，避免回到页面后误判仍在按
    window.addEventListener('blur', releaseAll);
    document.addEventListener('visibilitychange', function () {
      if (document.hidden) releaseAll();
    });

    // ---- 主循环：33ms 步进 + 上传画面 ----
    var timer = 0;
    function tick() {
      var mask = (edgeA ? A_MASK : 0) | (edgeB ? B_MASK : 0);
      edgeA = false; edgeB = false;
      try {
        exports.step(mask);
        reader.readInto(u32);
        ctx.putImageData(img, 0, 0);
      } catch (e) {
        clearInterval(timer);
        fail('运行中断：' + (e && e.message ? e.message : e));
      }
    }

    // 首帧立即出画面（TITLE），再进入节拍
    try {
      reader.readInto(u32);
      ctx.putImageData(img, 0, 0);
      ok();
    } catch (e) {
      fail('首帧渲染失败：' + (e && e.message ? e.message : e));
      return;
    }
    timer = setInterval(tick, STEP_MS);
  }

  function boot() {
    if (!el('screen')) { fail('页面缺少 #screen 画布'); return; }
    var url = (el('screen').getAttribute && el('screen').getAttribute('data-wasm')) || WASM_URL;

    if (!('WebAssembly' in window)) { fail('当前浏览器不支持 WebAssembly'); return; }

    if (typeof fetch === 'function') {
      fetch(url, { cache: 'no-cache' }).then(function (r) {
        if (!r.ok) throw new Error('HTTP ' + r.status + ' ' + url);
        return r.text();
      }).then(function (encoded) {
        var bytes = Uint8Array.from(atob(encoded.trim()), function (ch) { return ch.charCodeAt(0); });
        return WebAssembly.instantiate(bytes, {});
      }).then(function (r) {
        start(r.instance.exports);
      }).catch(function (e) {
        fail('加载 ' + url + ' 失败：' + (e && e.message ? e.message : e) +
             '（需要本地 HTTP 服务，例如 python -m http.server）');
      });
    } else {
      fail('当前浏览器缺少 WebAssembly 支持');
    }
  }

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', boot);
  } else {
    boot();
  }
})();
