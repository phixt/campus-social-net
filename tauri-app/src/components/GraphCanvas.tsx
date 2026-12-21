import React, { useEffect, useMemo, useRef, useState } from "react";
import {
  Crosshair,
  Eraser,
  Maximize2,
  Minus,
  Plus,
  Tag,
  Waypoints,
  Network,
  Users,
  Sparkles,
  Flag,
  MapPin,
} from "lucide-react";
import type { GraphSnapshot, GraphViewMode, HighlightState } from "../types/social";
import { colorForIndex, colorForWaveDepth, hexToRgbNorm, rgbForIndex } from "../lib/palette";

interface GraphCanvasProps {
  snapshot: GraphSnapshot | null;
  loading: boolean;
  viewMode: GraphViewMode;
  egoHops: number;
  selectedId: string | null;
  highlights: HighlightState;
  onViewModeChange: (mode: GraphViewMode) => void;
  onEgoHopsChange: (hops: number) => void;
  onSelectStudent: (id: string) => void;
  onFocusEgo: (id: string) => void;
  onRequestNeighborhood: (id: string) => void;
  onRequestPathSource: (id: string) => void;
  onRequestPathTarget: (id: string) => void;
  onRequestRecommend: (id: string) => void;
  onClearHighlights: () => void;
  focusRequest?: { id: string; seq: number } | null;
}

interface Camera {
  tx: number; // screen center offset X (px)
  ty: number; // screen center offset Y (px)
  scale: number; // world -> screen px
}

interface ContextMenuState {
  x: number;
  y: number;
  studentId: string;
  studentName: string;
  major: string;
  degree: number;
}

interface SpatialGrid {
  cellSize: number;
  buckets: Map<number, number[]>;
}

const EDGE_VS = `#version 300 es
precision highp float;
in vec2 aPos;
uniform vec2 uResolution;
uniform vec2 uTranslate;
uniform float uScale;
void main() {
  vec2 screen = aPos * uScale + uTranslate;
  vec2 clip = (screen / uResolution) * 2.0 - 1.0;
  gl_Position = vec4(clip.x, -clip.y, 0.0, 1.0);
}
`;

const EDGE_FS = `#version 300 es
precision mediump float;
uniform vec4 uColor;
out vec4 fragColor;
void main() {
  fragColor = uColor;
}
`;

const NODE_VS = `#version 300 es
precision highp float;
in vec2 aQuad;
in vec2 aCenter;
in float aBaseRadius;
in vec4 aColor;

uniform vec2 uResolution;
uniform vec2 uTranslate;
uniform float uScale;
uniform float uDpr;
uniform float uRadiusBoost;

out vec2 vLocal;
out vec4 vColor;
out float vPxRadius;

void main() {
  float pxR = clamp(aBaseRadius * pow(uScale, 0.34) * uRadiusBoost, 2.2, 18.0) * uDpr;
  vec2 screen = aCenter * uScale + uTranslate;
  vec2 offset = aQuad * (pxR + 1.5 * uDpr);
  vec2 pos = screen * uDpr + offset;
  vec2 clip = (pos / (uResolution * uDpr)) * 2.0 - 1.0;
  gl_Position = vec4(clip.x, -clip.y, 0.0, 1.0);
  vLocal = aQuad * (pxR + 1.5 * uDpr);
  vColor = aColor;
  vPxRadius = pxR;
}
`;

const NODE_FS = `#version 300 es
precision mediump float;
in vec2 vLocal;
in vec4 vColor;
in float vPxRadius;
uniform float uDpr;
out vec4 fragColor;
void main() {
  float d = length(vLocal);
  float aa = 1.0 * uDpr;
  float borderW = clamp(vPxRadius * 0.16, 0.8 * uDpr, 1.6 * uDpr);
  float outerAlpha = 1.0 - smoothstep(vPxRadius - aa, vPxRadius + aa * 0.5, d);
  if (outerAlpha <= 0.005) discard;
  float innerMask = 1.0 - smoothstep(vPxRadius - borderW - aa, vPxRadius - borderW, d);
  vec3 strokeCol = vec3(1.0, 1.0, 1.0);
  vec3 col = mix(strokeCol, vColor.rgb, innerMask);
  fragColor = vec4(col, vColor.a * outerAlpha);
}
`;

function compileShader(gl: WebGL2RenderingContext, type: number, src: string): WebGLShader {
  const sh = gl.createShader(type)!;
  gl.shaderSource(sh, src);
  gl.compileShader(sh);
  if (!gl.getShaderParameter(sh, gl.COMPILE_STATUS)) {
    const info = gl.getShaderInfoLog(sh);
    gl.deleteShader(sh);
    throw new Error(`Shader error: ${info}`);
  }
  return sh;
}

function createProgram(gl: WebGL2RenderingContext, vsSrc: string, fsSrc: string): WebGLProgram {
  const vs = compileShader(gl, gl.VERTEX_SHADER, vsSrc);
  const fs = compileShader(gl, gl.FRAGMENT_SHADER, fsSrc);
  const prog = gl.createProgram()!;
  gl.attachShader(prog, vs);
  gl.attachShader(prog, fs);
  gl.linkProgram(prog);
  gl.deleteShader(vs);
  gl.deleteShader(fs);
  if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) {
    const info = gl.getProgramInfoLog(prog);
    gl.deleteProgram(prog);
    throw new Error(`Program link error: ${info}`);
  }
  return prog;
}

function cellHash(cx: number, cy: number): number {
  return ((cx + 32768) << 16) ^ (cy + 32768);
}

function buildSpatialGrid(snapshot: GraphSnapshot): SpatialGrid {
  const n = snapshot.nodeCount;
  let minX = Infinity;
  let maxX = -Infinity;
  let minY = Infinity;
  let maxY = -Infinity;
  for (let i = 0; i < n; i++) {
    const x = snapshot.positions[i * 2];
    const y = snapshot.positions[i * 2 + 1];
    if (x < minX) minX = x;
    if (x > maxX) maxX = x;
    if (y < minY) minY = y;
    if (y > maxY) maxY = y;
  }
  const span = Math.max(maxX - minX, maxY - minY, 200);
  const cellSize = Math.max(24, span / Math.max(12, Math.sqrt(Math.max(n, 1)) * 1.4));
  const buckets = new Map<number, number[]>();
  for (let i = 0; i < n; i++) {
    const cx = Math.floor(snapshot.positions[i * 2] / cellSize);
    const cy = Math.floor(snapshot.positions[i * 2 + 1] / cellSize);
    const key = cellHash(cx, cy);
    let arr = buckets.get(key);
    if (!arr) {
      arr = [];
      buckets.set(key, arr);
    }
    arr.push(i);
  }
  return { cellSize, buckets };
}

function computeBaseRadius(
  degree: number,
  maxDegree: number,
  isCenter: boolean,
  nodeCount: number
): number {
  if (isCenter) return 11.5;
  const ratio = maxDegree > 0 ? Math.sqrt(degree / maxDegree) : 0;
  if (nodeCount <= 60) return 7.5 + ratio * 6.5;
  if (nodeCount <= 800) return 4.2 + ratio * 5.8;
  return 2.6 + ratio * 4.8;
}

function hasAnyHighlight(h: HighlightState): boolean {
  return (
    h.anchorId !== null ||
    h.firstDegree.size > 0 ||
    h.secondDegree.size > 0 ||
    h.recommended.size > 0 ||
    h.pathNodes.length > 0 ||
    h.traceWaveDepths.size > 0
  );
}

interface WebGLResources {
  gl: WebGL2RenderingContext;
  edgeProg: WebGLProgram;
  nodeProg: WebGLProgram;
  edgeVao: WebGLVertexArrayObject;
  edgeBuf: WebGLBuffer;
  nodeVao: WebGLVertexArrayObject;
  quadBuf: WebGLBuffer;
  posBuf: WebGLBuffer;
  radBuf: WebGLBuffer;
  colBuf: WebGLBuffer;
  edgeVertexCount: number;
  nodeCount: number;
}

export const GraphCanvas: React.FC<GraphCanvasProps> = ({
  snapshot,
  loading,
  viewMode,
  egoHops,
  selectedId,
  highlights,
  onViewModeChange,
  onEgoHopsChange,
  onSelectStudent,
  onFocusEgo,
  onRequestNeighborhood,
  onRequestPathSource,
  onRequestPathTarget,
  onRequestRecommend,
  onClearHighlights,
  focusRequest,
}) => {
  const containerRef = useRef<HTMLDivElement | null>(null);
  const glCanvasRef = useRef<HTMLCanvasElement | null>(null);
  const overlayCanvasRef = useRef<HTMLCanvasElement | null>(null);
  const glResRef = useRef<WebGLResources | null>(null);

  const cameraRef = useRef<Camera>({ tx: 0, ty: 0, scale: 1 });
  const sizeRef = useRef<{ w: number; h: number }>({ w: 800, h: 600 });
  const dragRef = useRef<{
    active: boolean;
    moved: boolean;
    startX: number;
    startY: number;
    origTx: number;
    origTy: number;
  }>({ active: false, moved: false, startX: 0, startY: 0, origTx: 0, origTy: 0 });

  const hoveredIdxRef = useRef<number>(-1);
  const rafRef = useRef<number | null>(null);
  const dirtyRef = useRef<boolean>(true);

  const [labelsEnabled, setLabelsEnabled] = useState(true);
  const [zoomPct, setZoomPct] = useState(100);
  const [rendererKind, setRendererKind] = useState<"WebGL2" | "Canvas2D">("WebGL2");
  const [hoveredInfo, setHoveredInfo] = useState<{
    id: string;
    name: string;
    major: string;
    degree: number;
    x: number;
    y: number;
  } | null>(null);
  const [contextMenu, setContextMenu] = useState<ContextMenuState | null>(null);

  // Derived per-snapshot structures (pure render indices)
  const { spatialGrid, sortedByDegree, adjPreview, baseRadii } = useMemo(() => {
    if (!snapshot || snapshot.nodeCount === 0) {
      return {
        spatialGrid: null as SpatialGrid | null,
        sortedByDegree: [] as number[],
        adjPreview: new Map<number, number[]>(),
        baseRadii: new Float32Array(0),
      };
    }
    const grid = buildSpatialGrid(snapshot);
    const order = Array.from({ length: snapshot.nodeCount }, (_, i) => i);
    order.sort((a, b) => snapshot.degrees[b] - snapshot.degrees[a]);

    const adj = new Map<number, number[]>();
    for (let i = 0; i < snapshot.edgeCount; i++) {
      const u = snapshot.edges[i * 2];
      const v = snapshot.edges[i * 2 + 1];
      let au = adj.get(u);
      if (!au) {
        au = [];
        adj.set(u, au);
      }
      au.push(v);
      let av = adj.get(v);
      if (!av) {
        av = [];
        adj.set(v, av);
      }
      av.push(u);
    }

    const radii = new Float32Array(snapshot.nodeCount);
    for (let i = 0; i < snapshot.nodeCount; i++) {
      const isCenter = snapshot.mode === "ego" && snapshot.hops[i] === 0;
      radii[i] = computeBaseRadius(
        snapshot.degrees[i],
        snapshot.maxDegree,
        isCenter,
        snapshot.nodeCount
      );
    }

    return {
      spatialGrid: grid,
      sortedByDegree: order,
      adjPreview: adj,
      baseRadii: radii,
    };
  }, [snapshot]);

  // Compute node colors array for WebGL2 / Canvas2D whenever snapshot or highlights change
  const nodeColors = useMemo(() => {
    if (!snapshot || snapshot.nodeCount === 0) return new Float32Array(0);
    const n = snapshot.nodeCount;
    const cols = new Float32Array(n * 4);
    const dimmed = hasAnyHighlight(highlights);

    const cSelected = hexToRgbNorm("#2563EB");
    const cFirst = hexToRgbNorm("#16A34A");
    const cSecond = hexToRgbNorm("#D97706");
    const cRec = hexToRgbNorm("#7A68C8");
    const cPath = hexToRgbNorm("#DC2626");
    const cDim = hexToRgbNorm("#C5CCD8");

    const pathSet = new Set(highlights.pathNodes);

    for (let i = 0; i < n; i++) {
      const id = snapshot.ids[i];
      let rgb: [number, number, number];
      let alpha = 0.94;

      if (pathSet.has(id)) {
        rgb = cPath;
        alpha = 1.0;
      } else if (highlights.traceWaveDepths.has(id)) {
        rgb = hexToRgbNorm(colorForWaveDepth(highlights.traceWaveDepths.get(id)!));
        alpha = 1.0;
      } else if (id === highlights.anchorId || (snapshot.mode === "ego" && snapshot.hops[i] === 0)) {
        rgb = cSelected;
        alpha = 1.0;
      } else if (highlights.firstDegree.has(id)) {
        rgb = cFirst;
        alpha = 0.98;
      } else if (highlights.secondDegree.has(id)) {
        rgb = cSecond;
        alpha = 0.96;
      } else if (highlights.recommended.has(id)) {
        rgb = cRec;
        alpha = 0.98;
      } else if (dimmed) {
        rgb = cDim;
        alpha = snapshot.nodeCount > 1000 ? 0.32 : 0.44;
      } else if (highlights.communityMap && highlights.communityMap.has(id)) {
        rgb = rgbForIndex(highlights.communityMap.get(id)!);
        alpha = 0.92;
      } else {
        rgb = rgbForIndex(snapshot.majorIds[i]);
        alpha = snapshot.nodeCount > 1000 ? 0.86 : 0.94;
      }

      cols[i * 4] = rgb[0];
      cols[i * 4 + 1] = rgb[1];
      cols[i * 4 + 2] = rgb[2];
      cols[i * 4 + 3] = alpha;
    }
    return cols;
  }, [snapshot, highlights]);

  // Initialize WebGL2 once
  useEffect(() => {
    const canvas = glCanvasRef.current;
    if (!canvas) return;
    const gl = canvas.getContext("webgl2", {
      antialias: true,
      alpha: true,
      premultipliedAlpha: false,
      powerPreference: "high-performance",
    });
    if (!gl) {
      setRendererKind("Canvas2D");
      return;
    }

    try {
      const edgeProg = createProgram(gl, EDGE_VS, EDGE_FS);
      const nodeProg = createProgram(gl, NODE_VS, NODE_FS);

      const edgeVao = gl.createVertexArray()!;
      const edgeBuf = gl.createBuffer()!;
      gl.bindVertexArray(edgeVao);
      gl.bindBuffer(gl.ARRAY_BUFFER, edgeBuf);
      const edgePosLoc = gl.getAttribLocation(edgeProg, "aPos");
      gl.enableVertexAttribArray(edgePosLoc);
      gl.vertexAttribPointer(edgePosLoc, 2, gl.FLOAT, false, 0, 0);

      const nodeVao = gl.createVertexArray()!;
      gl.bindVertexArray(nodeVao);

      const quadBuf = gl.createBuffer()!;
      gl.bindBuffer(gl.ARRAY_BUFFER, quadBuf);
      gl.bufferData(
        gl.ARRAY_BUFFER,
        new Float32Array([-1, -1, 1, -1, -1, 1, 1, 1]),
        gl.STATIC_DRAW
      );
      const quadLoc = gl.getAttribLocation(nodeProg, "aQuad");
      gl.enableVertexAttribArray(quadLoc);
      gl.vertexAttribPointer(quadLoc, 2, gl.FLOAT, false, 0, 0);

      const posBuf = gl.createBuffer()!;
      gl.bindBuffer(gl.ARRAY_BUFFER, posBuf);
      const centerLoc = gl.getAttribLocation(nodeProg, "aCenter");
      gl.enableVertexAttribArray(centerLoc);
      gl.vertexAttribPointer(centerLoc, 2, gl.FLOAT, false, 0, 0);
      gl.vertexAttribDivisor(centerLoc, 1);

      const radBuf = gl.createBuffer()!;
      gl.bindBuffer(gl.ARRAY_BUFFER, radBuf);
      const radLoc = gl.getAttribLocation(nodeProg, "aBaseRadius");
      gl.enableVertexAttribArray(radLoc);
      gl.vertexAttribPointer(radLoc, 1, gl.FLOAT, false, 0, 0);
      gl.vertexAttribDivisor(radLoc, 1);

      const colBuf = gl.createBuffer()!;
      gl.bindBuffer(gl.ARRAY_BUFFER, colBuf);
      const colLoc = gl.getAttribLocation(nodeProg, "aColor");
      gl.enableVertexAttribArray(colLoc);
      gl.vertexAttribPointer(colLoc, 4, gl.FLOAT, false, 0, 0);
      gl.vertexAttribDivisor(colLoc, 1);

      gl.bindVertexArray(null);

      glResRef.current = {
        gl,
        edgeProg,
        nodeProg,
        edgeVao,
        edgeBuf,
        nodeVao,
        quadBuf,
        posBuf,
        radBuf,
        colBuf,
        edgeVertexCount: 0,
        nodeCount: 0,
      };
      setRendererKind("WebGL2");
    } catch {
      setRendererKind("Canvas2D");
    }

    return () => {
      const res = glResRef.current;
      if (res) {
        const { gl: g } = res;
        g.deleteBuffer(res.edgeBuf);
        g.deleteBuffer(res.quadBuf);
        g.deleteBuffer(res.posBuf);
        g.deleteBuffer(res.radBuf);
        g.deleteBuffer(res.colBuf);
        g.deleteVertexArray(res.edgeVao);
        g.deleteVertexArray(res.nodeVao);
        g.deleteProgram(res.edgeProg);
        g.deleteProgram(res.nodeProg);
        glResRef.current = null;
      }
    };
  }, []);

  // Upload geometry to WebGL2 when snapshot changes
  useEffect(() => {
    const res = glResRef.current;
    if (!res || !snapshot) return;
    const { gl } = res;

    // Build flat edge segment positions [x0, y0, x1, y1, ...]
    const edgeVerts = new Float32Array(snapshot.edgeCount * 4);
    for (let i = 0; i < snapshot.edgeCount; i++) {
      const u = snapshot.edges[i * 2];
      const v = snapshot.edges[i * 2 + 1];
      edgeVerts[i * 4] = snapshot.positions[u * 2];
      edgeVerts[i * 4 + 1] = snapshot.positions[u * 2 + 1];
      edgeVerts[i * 4 + 2] = snapshot.positions[v * 2];
      edgeVerts[i * 4 + 3] = snapshot.positions[v * 2 + 1];
    }

    gl.bindBuffer(gl.ARRAY_BUFFER, res.edgeBuf);
    gl.bufferData(gl.ARRAY_BUFFER, edgeVerts, gl.STATIC_DRAW);
    res.edgeVertexCount = snapshot.edgeCount * 2;

    gl.bindBuffer(gl.ARRAY_BUFFER, res.posBuf);
    gl.bufferData(gl.ARRAY_BUFFER, snapshot.positions, gl.STATIC_DRAW);

    gl.bindBuffer(gl.ARRAY_BUFFER, res.radBuf);
    gl.bufferData(gl.ARRAY_BUFFER, baseRadii, gl.STATIC_DRAW);

    res.nodeCount = snapshot.nodeCount;
    dirtyRef.current = true;
  }, [snapshot, baseRadii]);

  // Upload colors to WebGL2 when highlight/community colors change
  useEffect(() => {
    const res = glResRef.current;
    if (res && nodeColors.length > 0) {
      const { gl } = res;
      gl.bindBuffer(gl.ARRAY_BUFFER, res.colBuf);
      gl.bufferData(gl.ARRAY_BUFFER, nodeColors, gl.DYNAMIC_DRAW);
    }
    dirtyRef.current = true;
  }, [nodeColors]);

  // Fit camera helper
  const fitCamera = () => {
    if (!snapshot || snapshot.nodeCount === 0) return;
    const { w, h } = sizeRef.current;
    let minX = Infinity;
    let maxX = -Infinity;
    let minY = Infinity;
    let maxY = -Infinity;
    for (let i = 0; i < snapshot.nodeCount; i++) {
      const x = snapshot.positions[i * 2];
      const y = snapshot.positions[i * 2 + 1];
      if (x < minX) minX = x;
      if (x > maxX) maxX = x;
      if (y < minY) minY = y;
      if (y > maxY) maxY = y;
    }
    const worldW = Math.max(maxX - minX, 120);
    const worldH = Math.max(maxY - minY, 120);
    const padX = Math.max(80, w * 0.12);
    const padY = Math.max(96, h * 0.14);
    const scale = Math.min((w - padX * 2) / worldW, (h - padY * 2) / worldH);
    const clampedScale = Math.max(0.05, Math.min(scale, 3.0));
    const cx = (minX + maxX) * 0.5;
    const cy = (minY + maxY) * 0.5;
    cameraRef.current = {
      scale: clampedScale,
      tx: w * 0.5 - cx * clampedScale,
      ty: h * 0.5 - cy * clampedScale,
    };
    setZoomPct(Math.round(clampedScale * 100));
    dirtyRef.current = true;
  };

  // Auto-fit camera whenever snapshot changes
  useEffect(() => {
    fitCamera();
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [snapshot]);

  // Pan to requested student node
  useEffect(() => {
    if (!focusRequest || !snapshot) return;
    const idx = snapshot.idToIndex.get(focusRequest.id);
    if (idx === undefined) return;
    const { w, h } = sizeRef.current;
    const wx = snapshot.positions[idx * 2];
    const wy = snapshot.positions[idx * 2 + 1];
    const targetScale = Math.max(
      cameraRef.current.scale,
      snapshot.nodeCount > 1000 ? 0.65 : 1.05
    );
    cameraRef.current = {
      scale: targetScale,
      tx: w * 0.5 - wx * targetScale,
      ty: h * 0.5 - wy * targetScale,
    };
    setZoomPct(Math.round(targetScale * 100));
    dirtyRef.current = true;
  }, [focusRequest, snapshot]);

  // Mark dirty when visual props change
  useEffect(() => {
    dirtyRef.current = true;
  }, [selectedId, highlights, labelsEnabled]);

  // Resize observer
  useEffect(() => {
    const el = containerRef.current;
    if (!el) return;
    const updateSize = () => {
      const rect = el.getBoundingClientRect();
      const w = Math.max(100, Math.floor(rect.width));
      const h = Math.max(100, Math.floor(rect.height));
      const dpr = Math.min(window.devicePixelRatio || 1, 2);
      sizeRef.current = { w, h };

      for (const cv of [glCanvasRef.current, overlayCanvasRef.current]) {
        if (cv) {
          cv.width = Math.floor(w * dpr);
          cv.height = Math.floor(h * dpr);
          cv.style.width = `${w}px`;
          cv.style.height = `${h}px`;
        }
      }
      if (snapshot && cameraRef.current.tx === 0 && cameraRef.current.ty === 0) {
        fitCamera();
      }
      dirtyRef.current = true;
    };
    updateSize();
    const ro = new ResizeObserver(updateSize);
    ro.observe(el);
    return () => ro.disconnect();
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [snapshot]);

  // Main render loop (only renders when dirtyRef.current === true -> 0% idle GPU/CPU!)
  useEffect(() => {
    const drawFrame = () => {
      if (dirtyRef.current) {
        dirtyRef.current = false;
        renderScene();
      }
      rafRef.current = requestAnimationFrame(drawFrame);
    };
    rafRef.current = requestAnimationFrame(drawFrame);
    return () => {
      if (rafRef.current !== null) cancelAnimationFrame(rafRef.current);
    };
  });

  const renderScene = () => {
    const { w, h } = sizeRef.current;
    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    const cam = cameraRef.current;
    const glRes = glResRef.current;
    const overlay = overlayCanvasRef.current;
    if (!overlay) return;
    const ctx = overlay.getContext("2d");
    if (!ctx) return;

    // 1) WebGL2 base pass
    if (glRes) {
      const { gl } = glRes;
      gl.viewport(0, 0, Math.floor(w * dpr), Math.floor(h * dpr));
      gl.clearColor(0, 0, 0, 0);
      gl.clear(gl.COLOR_BUFFER_BIT);

      if (snapshot && snapshot.nodeCount > 0) {
        gl.enable(gl.BLEND);
        gl.blendFuncSeparate(
          gl.SRC_ALPHA,
          gl.ONE_MINUS_SRC_ALPHA,
          gl.ONE,
          gl.ONE_MINUS_SRC_ALPHA
        );

        // Draw all base edges in ONE GPU call
        if (glRes.edgeVertexCount > 0) {
          const dimmed = hasAnyHighlight(highlights);
          let edgeAlpha = 0.24;
          if (snapshot.edgeCount > 15000) edgeAlpha = 0.055;
          else if (snapshot.edgeCount > 2000) edgeAlpha = 0.11;
          else if (snapshot.edgeCount > 300) edgeAlpha = 0.18;
          if (dimmed) edgeAlpha *= 0.45;

          gl.useProgram(glRes.edgeProg);
          gl.uniform2f(gl.getUniformLocation(glRes.edgeProg, "uResolution"), w, h);
          gl.uniform2f(gl.getUniformLocation(glRes.edgeProg, "uTranslate"), cam.tx, cam.ty);
          gl.uniform1f(gl.getUniformLocation(glRes.edgeProg, "uScale"), cam.scale);
          gl.uniform4f(
            gl.getUniformLocation(glRes.edgeProg, "uColor"),
            0.55,
            0.60,
            0.68,
            edgeAlpha
          );
          gl.bindVertexArray(glRes.edgeVao);
          gl.drawArrays(gl.LINES, 0, glRes.edgeVertexCount);
        }

        // Draw all base nodes in ONE GPU instanced call
        if (glRes.nodeCount > 0) {
          gl.useProgram(glRes.nodeProg);
          gl.uniform2f(gl.getUniformLocation(glRes.nodeProg, "uResolution"), w, h);
          gl.uniform2f(gl.getUniformLocation(glRes.nodeProg, "uTranslate"), cam.tx, cam.ty);
          gl.uniform1f(gl.getUniformLocation(glRes.nodeProg, "uScale"), cam.scale);
          gl.uniform1f(gl.getUniformLocation(glRes.nodeProg, "uDpr"), dpr);
          gl.uniform1f(
            gl.getUniformLocation(glRes.nodeProg, "uRadiusBoost"),
            snapshot.nodeCount <= 60 ? 1.15 : 1.0
          );
          gl.bindVertexArray(glRes.nodeVao);
          gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, glRes.nodeCount);
        }

        gl.bindVertexArray(null);
      }
    }

    // 2) Canvas2D overlay pass (fallback base if no WebGL2 + crisp highlights, traces & LOD labels)
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    ctx.clearRect(0, 0, w, h);
    if (!snapshot || snapshot.nodeCount === 0) return;

    const toScreenX = (wx: number) => wx * cam.scale + cam.tx;
    const toScreenY = (wy: number) => wy * cam.scale + cam.ty;
    const screenRadius = (i: number) =>
      Math.max(
        2.2,
        Math.min(
          18,
          baseRadii[i] *
            Math.pow(cam.scale, 0.34) *
            (snapshot.nodeCount <= 60 ? 1.15 : 1.0)
        )
      );

    // Fallback base draw if WebGL2 unavailable
    if (!glRes) {
      ctx.strokeStyle =
        snapshot.edgeCount > 10000 ? "rgba(140,152,172,0.08)" : "rgba(140,152,172,0.20)";
      ctx.lineWidth = 1;
      ctx.beginPath();
      for (let i = 0; i < snapshot.edgeCount; i++) {
        const u = snapshot.edges[i * 2];
        const v = snapshot.edges[i * 2 + 1];
        ctx.moveTo(toScreenX(snapshot.positions[u * 2]), toScreenY(snapshot.positions[u * 2 + 1]));
        ctx.lineTo(toScreenX(snapshot.positions[v * 2]), toScreenY(snapshot.positions[v * 2 + 1]));
      }
      ctx.stroke();

      for (let i = 0; i < snapshot.nodeCount; i++) {
        const sx = toScreenX(snapshot.positions[i * 2]);
        const sy = toScreenY(snapshot.positions[i * 2 + 1]);
        if (sx < -20 || sx > w + 20 || sy < -20 || sy > h + 20) continue;
        const r = screenRadius(i);
        const rr = Math.round(nodeColors[i * 4] * 255);
        const gg = Math.round(nodeColors[i * 4 + 1] * 255);
        const bb = Math.round(nodeColors[i * 4 + 2] * 255);
        const aa = nodeColors[i * 4 + 3];
        ctx.fillStyle = `rgba(${rr},${gg},${bb},${aa})`;
        ctx.beginPath();
        ctx.arc(sx, sy, r, 0, Math.PI * 2);
        ctx.fill();
      }
    }

    // 2a) Hovered node neighborhood edges
    const hovIdx = hoveredIdxRef.current;
    if (hovIdx >= 0 && hovIdx < snapshot.nodeCount) {
      const nbrs = adjPreview.get(hovIdx);
      if (nbrs && nbrs.length > 0) {
        const hx = toScreenX(snapshot.positions[hovIdx * 2]);
        const hy = toScreenY(snapshot.positions[hovIdx * 2 + 1]);
        ctx.strokeStyle = "rgba(37, 99, 235, 0.42)";
        ctx.lineWidth = 1.4;
        ctx.beginPath();
        for (const nb of nbrs) {
          ctx.moveTo(hx, hy);
          ctx.lineTo(
            toScreenX(snapshot.positions[nb * 2]),
            toScreenY(snapshot.positions[nb * 2 + 1])
          );
        }
        ctx.stroke();
      }
    }

    // 2b) BFS visited edges (Trace overlay)
    if (highlights.traceVisitedEdges.length > 0) {
      ctx.strokeStyle = "rgba(37, 99, 235, 0.42)";
      ctx.lineWidth = 1.6;
      ctx.beginPath();
      for (const [uId, vId] of highlights.traceVisitedEdges) {
        const u = snapshot.idToIndex.get(uId);
        const v = snapshot.idToIndex.get(vId);
        if (u === undefined || v === undefined) continue;
        ctx.moveTo(toScreenX(snapshot.positions[u * 2]), toScreenY(snapshot.positions[u * 2 + 1]));
        ctx.lineTo(toScreenX(snapshot.positions[v * 2]), toScreenY(snapshot.positions[v * 2 + 1]));
      }
      ctx.stroke();
    }

    // 2c) Broadcast wave edges
    if (highlights.traceWaveEdges.length > 0) {
      ctx.strokeStyle = "rgba(14, 165, 233, 0.62)";
      ctx.lineWidth = 2.0;
      ctx.beginPath();
      for (const [uId, vId] of highlights.traceWaveEdges) {
        const u = snapshot.idToIndex.get(uId);
        const v = snapshot.idToIndex.get(vId);
        if (u === undefined || v === undefined) continue;
        ctx.moveTo(toScreenX(snapshot.positions[u * 2]), toScreenY(snapshot.positions[u * 2 + 1]));
        ctx.lineTo(toScreenX(snapshot.positions[v * 2]), toScreenY(snapshot.positions[v * 2 + 1]));
      }
      ctx.stroke();
    }

    // 2d) Shortest path edges + crisp nodes
    if (highlights.pathNodes.length >= 2) {
      ctx.strokeStyle = "#DC2626";
      ctx.lineWidth = 3.2;
      ctx.lineCap = "round";
      ctx.lineJoin = "round";
      ctx.beginPath();
      let started = false;
      for (const id of highlights.pathNodes) {
        const idx = snapshot.idToIndex.get(id);
        if (idx === undefined) continue;
        const sx = toScreenX(snapshot.positions[idx * 2]);
        const sy = toScreenY(snapshot.positions[idx * 2 + 1]);
        if (!started) {
          ctx.moveTo(sx, sy);
          started = true;
        } else {
          ctx.lineTo(sx, sy);
        }
      }
      ctx.stroke();
    }

    // 2e) Focus rings for selected, hovered, anchor, path nodes
    const drawRing = (idx: number, color: string, ringPad: number, lineW: number) => {
      const sx = toScreenX(snapshot.positions[idx * 2]);
      const sy = toScreenY(snapshot.positions[idx * 2 + 1]);
      if (sx < -30 || sx > w + 30 || sy < -30 || sy > h + 30) return;
      const r = Math.max(screenRadius(idx), 5.5) + ringPad;
      ctx.strokeStyle = "#FFFFFF";
      ctx.lineWidth = lineW + 2;
      ctx.beginPath();
      ctx.arc(sx, sy, r, 0, Math.PI * 2);
      ctx.stroke();
      ctx.strokeStyle = color;
      ctx.lineWidth = lineW;
      ctx.beginPath();
      ctx.arc(sx, sy, r, 0, Math.PI * 2);
      ctx.stroke();
    };

    for (const pid of highlights.pathNodes) {
      const idx = snapshot.idToIndex.get(pid);
      if (idx !== undefined) drawRing(idx, "#DC2626", 3, 2.2);
    }

    if (selectedId) {
      const selIdx = snapshot.idToIndex.get(selectedId);
      if (selIdx !== undefined) {
        drawRing(selIdx, "#2563EB", 4, 2.4);
      }
    }

    if (hovIdx >= 0 && hovIdx < snapshot.nodeCount) {
      drawRing(hovIdx, "#181A1F", 3, 1.8);
    }

    // 2f) Smart LOD screen-space labels with collision avoidance
    if (!labelsEnabled) return;

    const priorityIndices: number[] = [];
    const seen = new Set<number>();
    const pushIdx = (idx: number | undefined) => {
      if (idx !== undefined && idx >= 0 && idx < snapshot.nodeCount && !seen.has(idx)) {
        seen.add(idx);
        priorityIndices.push(idx);
      }
    };

    if (hovIdx >= 0) pushIdx(hovIdx);
    if (selectedId) pushIdx(snapshot.idToIndex.get(selectedId));
    if (snapshot.centerId) pushIdx(snapshot.idToIndex.get(snapshot.centerId));
    if (highlights.anchorId) pushIdx(snapshot.idToIndex.get(highlights.anchorId));
    for (const pid of highlights.pathNodes) pushIdx(snapshot.idToIndex.get(pid));
    for (const rid of highlights.recommended) pushIdx(snapshot.idToIndex.get(rid));
    for (const fid of highlights.firstDegree) {
      if (priorityIndices.length > 48) break;
      pushIdx(snapshot.idToIndex.get(fid));
    }

    // Add top-degree visible candidates based on zoom & scale
    let maxLabels = 36;
    if (snapshot.nodeCount <= 60) {
      maxLabels = 64;
    } else if (cam.scale > 1.35) {
      maxLabels = 75;
    } else if (cam.scale > 0.75) {
      maxLabels = 45;
    } else {
      maxLabels = 24;
    }

    for (let k = 0; k < sortedByDegree.length && priorityIndices.length < maxLabels * 3; k++) {
      const idx = sortedByDegree[k];
      if (seen.has(idx)) continue;
      const sx = toScreenX(snapshot.positions[idx * 2]);
      const sy = toScreenY(snapshot.positions[idx * 2 + 1]);
      if (sx < 16 || sx > w - 16 || sy < 56 || sy > h - 24) continue;
      // Only show low-degree labels when zoomed in or on small graphs
      if (
        snapshot.nodeCount > 60 &&
        cam.scale < 0.85 &&
        snapshot.degrees[idx] < Math.max(8, snapshot.maxDegree * 0.45) &&
        !(snapshot.mode === "ego" && snapshot.hops[idx] <= 1)
      ) {
        continue;
      }
      pushIdx(idx);
    }

    ctx.font = '500 11.5px "Segoe UI Variable Text", "Microsoft YaHei UI", sans-serif';
    ctx.textAlign = "center";
    ctx.textBaseline = "middle";

    const placedBoxes: Array<[number, number, number, number]> = [];
    let drawnLabels = 0;

    for (const idx of priorityIndices) {
      if (drawnLabels >= maxLabels) break;
      const sx = toScreenX(snapshot.positions[idx * 2]);
      const sy = toScreenY(snapshot.positions[idx * 2 + 1]);
      if (sx < -40 || sx > w + 40 || sy < -20 || sy > h + 20) continue;

      const isCritical =
        idx === hovIdx ||
        snapshot.ids[idx] === selectedId ||
        snapshot.ids[idx] === snapshot.centerId ||
        highlights.pathNodes.includes(snapshot.ids[idx]);

      const label =
        snapshot.nodeCount <= 60 || isCritical
          ? `${snapshot.names[idx]} (${snapshot.ids[idx]})`
          : snapshot.names[idx];

      const r = screenRadius(idx);
      const tw = ctx.measureText(label).width;
      const bw = tw + 12;
      const bh = 20;
      const lx = sx - bw * 0.5;
      const ly = sy - r - bh - 5;

      if (!isCritical) {
        let overlaps = false;
        for (const [bx1, by1, bx2, by2] of placedBoxes) {
          if (lx < bx2 + 4 && lx + bw > bx1 - 4 && ly < by2 + 3 && ly + bh > by1 - 3) {
            overlaps = true;
            break;
          }
        }
        if (overlaps) continue;
      }

      placedBoxes.push([lx, ly, lx + bw, ly + bh]);
      drawnLabels++;

      // Crisp flat rounded pill behind label
      ctx.fillStyle = isCritical ? "#181A1F" : "rgba(255, 255, 255, 0.92)";
      ctx.strokeStyle = isCritical ? "#181A1F" : "rgba(226, 230, 238, 0.95)";
      ctx.lineWidth = 1;
      ctx.beginPath();
      ctx.roundRect(lx, ly, bw, bh, 999);
      ctx.fill();
      ctx.stroke();

      ctx.fillStyle = isCritical ? "#FFFFFF" : "#272B33";
      ctx.fillText(label, sx, ly + bh * 0.5 + 0.5);
    }
  };

  // Spatial hit test
  const pickNodeAtScreen = (sx: number, sy: number): number => {
    if (!snapshot || !spatialGrid || snapshot.nodeCount === 0) return -1;
    const cam = cameraRef.current;
    const wx = (sx - cam.tx) / cam.scale;
    const wy = (sy - cam.ty) / cam.scale;
    const cx = Math.floor(wx / spatialGrid.cellSize);
    const cy = Math.floor(wy / spatialGrid.cellSize);

    let bestIdx = -1;
    let bestDist2 = Infinity;
    for (let dx = -1; dx <= 1; dx++) {
      for (let dy = -1; dy <= 1; dy++) {
        const list = spatialGrid.buckets.get(cellHash(cx + dx, cy + dy));
        if (!list) continue;
        for (const idx of list) {
          const nsx = snapshot.positions[idx * 2] * cam.scale + cam.tx;
          const nsy = snapshot.positions[idx * 2 + 1] * cam.scale + cam.ty;
          const dist2 = (nsx - sx) * (nsx - sx) + (nsy - sy) * (nsy - sy);
          const hitR = Math.max(
            9,
            baseRadii[idx] * Math.pow(cam.scale, 0.34) + 4
          );
          if (dist2 <= hitR * hitR && dist2 < bestDist2) {
            bestDist2 = dist2;
            bestIdx = idx;
          }
        }
      }
    }
    return bestIdx;
  };

  // Pointer & wheel interactions
  const handleWheel = (e: React.WheelEvent<HTMLDivElement>) => {
    e.preventDefault();
    const rect = containerRef.current?.getBoundingClientRect();
    if (!rect) return;
    const mx = e.clientX - rect.left;
    const my = e.clientY - rect.top;
    const cam = cameraRef.current;
    const factor = e.deltaY < 0 ? 1.15 : 1 / 1.15;
    const newScale = Math.max(0.04, Math.min(cam.scale * factor, 14.0));
    const ratio = newScale / cam.scale;
    cameraRef.current = {
      scale: newScale,
      tx: mx - (mx - cam.tx) * ratio,
      ty: my - (my - cam.ty) * ratio,
    };
    setZoomPct(Math.round(newScale * 100));
    setContextMenu(null);
    dirtyRef.current = true;
  };

  const handlePointerDown = (e: React.PointerEvent<HTMLDivElement>) => {
    if (e.button !== 0) return;
    setContextMenu(null);
    dragRef.current = {
      active: true,
      moved: false,
      startX: e.clientX,
      startY: e.clientY,
      origTx: cameraRef.current.tx,
      origTy: cameraRef.current.ty,
    };
    e.currentTarget.setPointerCapture(e.pointerId);
  };

  const handlePointerMove = (e: React.PointerEvent<HTMLDivElement>) => {
    const rect = containerRef.current?.getBoundingClientRect();
    if (!rect) return;
    const sx = e.clientX - rect.left;
    const sy = e.clientY - rect.top;

    if (dragRef.current.active) {
      const dx = e.clientX - dragRef.current.startX;
      const dy = e.clientY - dragRef.current.startY;
      if (Math.abs(dx) > 3 || Math.abs(dy) > 3) {
        dragRef.current.moved = true;
      }
      cameraRef.current.tx = dragRef.current.origTx + dx;
      cameraRef.current.ty = dragRef.current.origTy + dy;
      dirtyRef.current = true;
      return;
    }

    const idx = pickNodeAtScreen(sx, sy);
    if (idx !== hoveredIdxRef.current) {
      hoveredIdxRef.current = idx;
      dirtyRef.current = true;
    }
    if (idx >= 0 && snapshot) {
      setHoveredInfo({
        id: snapshot.ids[idx],
        name: snapshot.names[idx],
        major: snapshot.majors[idx],
        degree: snapshot.degrees[idx],
        x: sx,
        y: sy,
      });
    } else if (hoveredInfo !== null) {
      setHoveredInfo(null);
    }
  };

  const handlePointerUp = (e: React.PointerEvent<HTMLDivElement>) => {
    if (!dragRef.current.active) return;
    const wasMoved = dragRef.current.moved;
    dragRef.current.active = false;
    e.currentTarget.releasePointerCapture(e.pointerId);

    if (!wasMoved && snapshot) {
      const rect = containerRef.current?.getBoundingClientRect();
      if (!rect) return;
      const idx = pickNodeAtScreen(e.clientX - rect.left, e.clientY - rect.top);
      if (idx >= 0) {
        onSelectStudent(snapshot.ids[idx]);
      }
    }
  };

  const handleDoubleClick = (e: React.MouseEvent<HTMLDivElement>) => {
    if (!snapshot) return;
    const rect = containerRef.current?.getBoundingClientRect();
    if (!rect) return;
    const idx = pickNodeAtScreen(e.clientX - rect.left, e.clientY - rect.top);
    if (idx >= 0) {
      onFocusEgo(snapshot.ids[idx]);
    }
  };

  const handleContextMenu = (e: React.MouseEvent<HTMLDivElement>) => {
    e.preventDefault();
    if (!snapshot) return;
    const rect = containerRef.current?.getBoundingClientRect();
    if (!rect) return;
    const sx = e.clientX - rect.left;
    const sy = e.clientY - rect.top;
    const idx = pickNodeAtScreen(sx, sy);
    if (idx >= 0) {
      onSelectStudent(snapshot.ids[idx]);
      setContextMenu({
        x: Math.min(sx, rect.width - 196),
        y: Math.min(sy, rect.height - 230),
        studentId: snapshot.ids[idx],
        studentName: snapshot.names[idx],
        major: snapshot.majors[idx],
        degree: snapshot.degrees[idx],
      });
    } else {
      setContextMenu(null);
    }
  };

  const zoomBy = (factor: number) => {
    const { w, h } = sizeRef.current;
    const cam = cameraRef.current;
    const newScale = Math.max(0.04, Math.min(cam.scale * factor, 14.0));
    const ratio = newScale / cam.scale;
    cameraRef.current = {
      scale: newScale,
      tx: w * 0.5 - (w * 0.5 - cam.tx) * ratio,
      ty: h * 0.5 - (h * 0.5 - cam.ty) * ratio,
    };
    setZoomPct(Math.round(newScale * 100));
    dirtyRef.current = true;
  };

  const activeHighlight = hasAnyHighlight(highlights);

  return (
    <div
      ref={containerRef}
      className="relative h-full w-full overflow-hidden rounded-[22px] border border-[#E5E8EE] bg-white select-none"
      onWheel={handleWheel}
      onPointerDown={handlePointerDown}
      onPointerMove={handlePointerMove}
      onPointerUp={handlePointerUp}
      onPointerLeave={() => {
        hoveredIdxRef.current = -1;
        setHoveredInfo(null);
        dirtyRef.current = true;
      }}
      onDoubleClick={handleDoubleClick}
      onContextMenu={handleContextMenu}
      style={{ cursor: dragRef.current.active ? "grabbing" : hoveredInfo ? "pointer" : "grab" }}
    >
      <canvas ref={glCanvasRef} className="absolute inset-0 block h-full w-full" />
      <canvas ref={overlayCanvasRef} className="pointer-events-none absolute inset-0 block h-full w-full" />

      {/* Top-Left Floating Flat Control Bar */}
      <div
        className="absolute top-3.5 left-3.5 z-10 flex flex-wrap items-center gap-2"
        onPointerDown={(e) => e.stopPropagation()}
      >
        {/* View Mode Segmented Pill */}
        <div className="flex items-center rounded-full border border-[#E5E8EE] bg-[#F4F5F7] p-1">
          <button
            type="button"
            onClick={() => onViewModeChange("full")}
            className={`flex items-center gap-1.5 rounded-full px-3 py-1.5 text-xs font-medium transition-colors ${
              viewMode === "full"
                ? "bg-white text-[#181A1F] shadow-[0_1px_2px_rgba(0,0,0,0.06)]"
                : "text-[#5F6672] hover:text-[#181A1F]"
            }`}
          >
            <Network className="h-3.5 w-3.5" />
            全图视图
          </button>
          <button
            type="button"
            onClick={() => onViewModeChange("ego")}
            className={`flex items-center gap-1.5 rounded-full px-3 py-1.5 text-xs font-medium transition-colors ${
              viewMode === "ego"
                ? "bg-white text-[#181A1F] shadow-[0_1px_2px_rgba(0,0,0,0.06)]"
                : "text-[#5F6672] hover:text-[#181A1F]"
            }`}
          >
            <Crosshair className="h-3.5 w-3.5" />
            Ego 焦点
          </button>
        </div>

        {/* Ego Hops Toggle */}
        {viewMode === "ego" && (
          <div className="flex items-center rounded-full border border-[#E5E8EE] bg-white px-2 py-1 text-xs">
            <span className="px-1.5 text-[#707885]">半径</span>
            {[1, 2].map((h) => (
              <button
                key={h}
                type="button"
                onClick={() => onEgoHopsChange(h)}
                className={`rounded-full px-2.5 py-0.5 font-medium transition-colors ${
                  egoHops === h
                    ? "bg-[#2563EB] text-white"
                    : "text-[#5F6672] hover:bg-[#F2F4F7]"
                }`}
              >
                {h} 跳
              </button>
            ))}
          </div>
        )}

        {/* Zoom & Utility Pills */}
        <div className="flex items-center gap-0.5 rounded-full border border-[#E5E8EE] bg-white p-1">
          <button
            type="button"
            onClick={() => zoomBy(1.25)}
            title="放大"
            className="rounded-full p-1.5 text-[#4B5260] hover:bg-[#F2F4F7] hover:text-[#181A1F]"
          >
            <Plus className="h-3.5 w-3.5" />
          </button>
          <span className="font-mono-num min-w-[44px] text-center text-[11px] font-medium text-[#5F6672]">
            {zoomPct}%
          </span>
          <button
            type="button"
            onClick={() => zoomBy(1 / 1.25)}
            title="缩小"
            className="rounded-full p-1.5 text-[#4B5260] hover:bg-[#F2F4F7] hover:text-[#181A1F]"
          >
            <Minus className="h-3.5 w-3.5" />
          </button>
          <div className="mx-1 h-4 w-px bg-[#E6E8EE]" />
          <button
            type="button"
            onClick={fitCamera}
            title="自适应居中"
            className="rounded-full p-1.5 text-[#4B5260] hover:bg-[#F2F4F7] hover:text-[#181A1F]"
          >
            <Maximize2 className="h-3.5 w-3.5" />
          </button>
          <button
            type="button"
            onClick={() => setLabelsEnabled((v) => !v)}
            title="切换节点标签"
            className={`rounded-full p-1.5 transition-colors ${
              labelsEnabled
                ? "bg-[#EEF4FF] text-[#2563EB]"
                : "text-[#5F6672] hover:bg-[#F2F4F7]"
            }`}
          >
            <Tag className="h-3.5 w-3.5" />
          </button>
          {activeHighlight && (
            <button
              type="button"
              onClick={onClearHighlights}
              title="清除高亮与社群着色"
              className="ml-0.5 flex items-center gap-1 rounded-full bg-[#FEF2F2] px-2.5 py-1 text-xs font-medium text-[#DC2626] hover:bg-[#FEE2E2]"
            >
              <Eraser className="h-3.5 w-3.5" />
              清除高亮
            </button>
          )}
        </div>
      </div>

      {/* Top-Right Render Metrics Pill */}
      {snapshot && (
        <div className="pointer-events-none absolute top-3.5 right-3.5 z-10 flex items-center gap-2 rounded-full border border-[#E5E8EE] bg-white/95 px-3.5 py-1.5 text-xs text-[#5F6672]">
          <span className="inline-block h-2 w-2 rounded-full bg-[#16A34A]" />
          <span className="font-medium text-[#181A1F]">{rendererKind}</span>
          <span className="text-[#D0D5DD]">·</span>
          <span className="font-mono-num">
            {snapshot.nodeCount.toLocaleString()} 点 / {snapshot.edgeCount.toLocaleString()} 边
          </span>
          <span className="text-[#D0D5DD]">·</span>
          <span className="font-mono-num text-[#707885]">
            布局 {snapshot.layoutMs.toFixed(1)} ms
          </span>
        </div>
      )}

      {/* Bottom-Right Contextual Flat Legend */}
      <div className="pointer-events-none absolute right-3.5 bottom-3.5 z-10 flex flex-wrap items-center gap-3 rounded-full border border-[#E5E8EE] bg-white/95 px-3.5 py-1.5 text-[11px] text-[#5F6672]">
        {highlights.pathNodes.length > 0 ? (
          <>
            <span className="flex items-center gap-1.5">
              <i className="inline-block h-2.5 w-2.5 rounded-full bg-[#DC2626]" />
              最短路径节点
            </span>
            <span className="flex items-center gap-1.5">
              <i className="inline-block h-2.5 w-2.5 rounded-full bg-[#2563EB]" />
              BFS 访问边
            </span>
          </>
        ) : highlights.traceWaveDepths.size > 0 ? (
          <>
            <span className="flex items-center gap-1.5">
              <i className="inline-block h-2.5 w-2.5 rounded-full bg-[#2563EB]" />
              源点
            </span>
            <span className="flex items-center gap-1.5">
              <i className="inline-block h-2.5 w-2.5 rounded-full bg-[#14B8A6]" />
              传播中层
            </span>
            <span className="flex items-center gap-1.5">
              <i className="inline-block h-2.5 w-2.5 rounded-full bg-[#EA580C]" />
              外圈波次
            </span>
          </>
        ) : highlights.firstDegree.size > 0 || highlights.secondDegree.size > 0 ? (
          <>
            <span className="flex items-center gap-1.5">
              <i className="inline-block h-2.5 w-2.5 rounded-full bg-[#2563EB]" />
              中心学生
            </span>
            <span className="flex items-center gap-1.5">
              <i className="inline-block h-2.5 w-2.5 rounded-full bg-[#16A34A]" />
              1 度好友
            </span>
            <span className="flex items-center gap-1.5">
              <i className="inline-block h-2.5 w-2.5 rounded-full bg-[#D97706]" />
              2 度好友
            </span>
          </>
        ) : highlights.recommended.size > 0 ? (
          <>
            <span className="flex items-center gap-1.5">
              <i className="inline-block h-2.5 w-2.5 rounded-full bg-[#2563EB]" />
              目标学生
            </span>
            <span className="flex items-center gap-1.5">
              <i className="inline-block h-2.5 w-2.5 rounded-full bg-[#7A68C8]" />
              Top-K 推荐候选
            </span>
          </>
        ) : highlights.communityMap ? (
          <span className="flex items-center gap-1.5">
            <i
              className="inline-block h-2.5 w-2.5 rounded-full"
              style={{ background: colorForIndex(0) }}
            />
            当前按 LPA 社群划分着色
          </span>
        ) : (
          <span className="text-[#707885]">
            滚轮缩放 · 拖拽平移 · 双击进入 Ego 焦点 · 右键节点快捷操作
          </span>
        )}
      </div>

      {/* Hover Tooltip (clean flat rounded card) */}
      {hoveredInfo && !contextMenu && (
        <div
          className="pointer-events-none absolute z-20 rounded-2xl border border-[#E5E8EE] bg-white px-3 py-2 text-xs shadow-[0_4px_16px_rgba(15,23,42,0.08)]"
          style={{
            left: Math.min(hoveredInfo.x + 14, sizeRef.current.w - 210),
            top: Math.max(12, hoveredInfo.y - 54),
          }}
        >
          <div className="flex items-center gap-2">
            <span className="font-semibold text-[#181A1F]">{hoveredInfo.name}</span>
            <span className="font-mono-num rounded-full bg-[#F2F4F7] px-2 py-0.5 text-[11px] text-[#5F6672]">
              {hoveredInfo.id}
            </span>
          </div>
          <div className="mt-1 flex items-center gap-2 text-[11px] text-[#6B7280]">
            <span>{hoveredInfo.major}</span>
            <span>·</span>
            <span className="font-mono-num">好友 {hoveredInfo.degree}</span>
          </div>
        </div>
      )}

      {/* Right-Click Flat Context Menu */}
      {contextMenu && (
        <div
          className="absolute z-30 w-48 overflow-hidden rounded-2xl border border-[#E5E8EE] bg-white p-1.5 shadow-[0_10px_30px_rgba(15,23,42,0.10)]"
          style={{ left: contextMenu.x, top: contextMenu.y }}
          onPointerDown={(e) => e.stopPropagation()}
        >
          <div className="mb-1 border-b border-[#F0F2F5] px-2.5 py-1.5">
            <div className="truncate text-xs font-semibold text-[#181A1F]">
              {contextMenu.studentName}
            </div>
            <div className="font-mono-num text-[11px] text-[#707885]">
              {contextMenu.studentId} · 度数 {contextMenu.degree}
            </div>
          </div>
          {[
            {
              label: "设为 Ego 焦点子图",
              icon: Crosshair,
              action: () => onFocusEgo(contextMenu.studentId),
            },
            {
              label: "高亮 1 / 2 度好友",
              icon: Users,
              action: () => onRequestNeighborhood(contextMenu.studentId),
            },
            {
              label: "设为最短链起点",
              icon: MapPin,
              action: () => onRequestPathSource(contextMenu.studentId),
            },
            {
              label: "设为最短链终点",
              icon: Flag,
              action: () => onRequestPathTarget(contextMenu.studentId),
            },
            {
              label: "查看好友推荐 Top-K",
              icon: Sparkles,
              action: () => onRequestRecommend(contextMenu.studentId),
            },
          ].map((item) => (
            <button
              key={item.label}
              type="button"
              onClick={() => {
                item.action();
                setContextMenu(null);
              }}
              className="flex w-full items-center gap-2 rounded-xl px-2.5 py-1.5 text-left text-xs text-[#2B303A] transition-colors hover:bg-[#F3F5F8]"
            >
              <item.icon className="h-3.5 w-3.5 text-[#5F6672]" />
              {item.label}
            </button>
          ))}
        </div>
      )}

      {/* Empty or Loading State */}
      {(!snapshot || snapshot.nodeCount === 0) && !loading && (
        <div className="pointer-events-none absolute inset-0 flex flex-col items-center justify-center gap-2 text-center">
          <div className="flex h-12 w-12 items-center justify-center rounded-2xl bg-[#F4F5F7] text-[#8C93A0]">
            <Waypoints className="h-6 w-6" />
          </div>
          <p className="text-sm font-medium text-[#374151]">当前社交网络为空</p>
          <p className="text-xs text-[#8C93A0]">
            请在顶部选择预设数据集（tiny / 500 / 5000）或导入 CSV 文件
          </p>
        </div>
      )}

      {loading && (
        <div className="absolute inset-0 z-20 flex items-center justify-center bg-white/75">
          <div className="flex items-center gap-2.5 rounded-full border border-[#E5E8EE] bg-white px-4 py-2 text-xs font-medium text-[#374151]">
            <span className="inline-block h-3.5 w-3.5 animate-spin rounded-full border-2 border-[#2563EB] border-t-transparent" />
            正在通过 C11 核心构建与并行布局图数据...
          </div>
        </div>
      )}
    </div>
  );
};
