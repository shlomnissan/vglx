<script setup lang="ts">
import { ref, nextTick, onMounted, onBeforeUnmount } from 'vue';
import { useRouter } from 'vitepress';

const canvas = ref<HTMLCanvasElement | null>(null);
const showContent = ref(false);
const warping = ref(false);
const router = useRouter();

const MAX_PIXEL_RATIO = 2;
const GAS_SCALE = 0.5;
const STAR_CAPACITY = 16000;
const STAR_AREA = 380;
const STAR_SEED = 11;
const STAR_STRIDE = 7;

const STAR_FADE_START = 0.15;
const STAR_FADE_END = 1.05;
const GAS_FADE_START = 0.65;
const MOTION_START = 1.75;
const WARP_DURATION = 2000;
const WARP_SPEED = 900;

const SCREEN_VERT = `#version 300 es
void main() {
  gl_Position = vec4(float((gl_VertexID << 1) & 2) * 2.0 - 1.0, float(gl_VertexID & 2) * 2.0 - 1.0, 0.0, 1.0);
}`;

const GAS_FRAG = `#version 300 es
precision highp float;
uniform vec2 u_resolution;
uniform float u_time;
uniform float u_opacity;
uniform vec4 u_shield;
out vec4 o_color;

const vec3 BG     = vec3(0.106, 0.106, 0.122);
const vec3 DEEP   = vec3(0.062, 0.064, 0.082);
const vec3 BLUE   = vec3(0.149, 0.682, 1.000);
const vec3 VIOLET = vec3(0.545, 0.361, 0.965);
const vec3 PINK   = vec3(0.925, 0.282, 0.600);

const float GLOW = 0.24;
const float CORE = 1.4;
const float SHIELD_FLOOR = 0.3;
const mat2 OCTAVE = mat2(1.6, 1.2, -1.2, 1.6);

vec2 gradient(vec2 p) {
  vec3 q = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973));
  q += dot(q, q.yzx + 33.33);
  return fract((q.xx + q.yz) * q.zy) * 2.0 - 1.0;
}

float noise(vec2 p) {
  vec2 cell = floor(p), t = fract(p);
  vec2 blend = t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
  float a = dot(gradient(cell), t);
  float b = dot(gradient(cell + vec2(1.0, 0.0)), t - vec2(1.0, 0.0));
  float c = dot(gradient(cell + vec2(0.0, 1.0)), t - vec2(0.0, 1.0));
  float d = dot(gradient(cell + vec2(1.0, 1.0)), t - vec2(1.0, 1.0));
  return mix(mix(a, b, blend.x), mix(c, d, blend.x), blend.y);
}

float fbm(vec2 p) {
  float sum = 0.0, amplitude = 0.5;
  for (int i = 0; i < 5; i++) {
    sum += amplitude * noise(p);
    p = OCTAVE * p;
    amplitude *= 0.5;
  }
  return sum;
}

float lobe(vec2 p, vec2 center, vec2 radius) {
  vec2 d = (p - center) / radius;
  return exp(-dot(d, d));
}

void main() {
  vec2 p = (gl_FragCoord.xy - 0.5 * u_resolution) / u_resolution.y;
  float halfWidth = 0.5 * u_resolution.x / u_resolution.y;
  float height = gl_FragCoord.y / u_resolution.y;

  vec2 q = p * 1.15 + vec2(3.1, 1.7);
  vec2 warp = vec2(
    fbm(q + vec2(0.0, 0.008 * u_time)),
    fbm(q + vec2(5.2, 1.3) - vec2(0.007 * u_time, 0.0)));
  vec2 flow = q + 1.9 * warp + vec2(0.0035 * u_time, 0.0);
  float cloud = smoothstep(-0.2, 0.45, fbm(flow * 0.9));
  float filaments = clamp(1.0 - 2.6 * abs(fbm(flow * 2.0 + 7.0)), 0.0, 1.0);
  float lanes = smoothstep(0.0, 0.35, fbm(flow * 1.5 - 3.0));
  float density = cloud * (0.3 + 0.7 * filaments * filaments) * (1.0 - 0.7 * lanes);

  float hue = fbm(p * 0.7 + 0.8 * warp + 11.0) + 0.3 * p.x / max(halfWidth, 0.4);
  vec3 tint = mix(BLUE, VIOLET, smoothstep(-0.25, 0.05, hue));
  tint = mix(tint, PINK, smoothstep(0.05, 0.35, hue));

  float reach = max(halfWidth, 0.42);
  float frame = 0.14
    + 0.9 * lobe(p, vec2(-0.70 * reach, -0.10), vec2(0.62 * reach, 0.34))
    + lobe(p, vec2(0.74 * reach, 0.20), vec2(0.58 * reach, 0.36));
  float core = lobe(p, vec2(0.66 * reach, 0.16), vec2(0.30 * reach, 0.24));
  float shield = mix(SHIELD_FLOOR, 1.0, smoothstep(0.6, 1.5, length((p - u_shield.xy) / u_shield.zw)));

  vec3 color = mix(BG, DEEP, smoothstep(0.26, 0.92, height));
  color += tint * (density * (min(frame, 1.0) + CORE * core) + 0.12 * cloud * core) * shield * GLOW;
  o_color = vec4(mix(BG, color, u_opacity), 1.0);
}`;

const BLIT_FRAG = `#version 300 es
precision highp float;
uniform sampler2D u_gas;
uniform vec2 u_resolution;
out vec4 o_color;

float hash(vec2 p) {
  vec3 q = fract(vec3(p.xyx) * 0.1031);
  q += dot(q, q.yzx + 33.33);
  return fract((q.x + q.y) * q.z);
}

void main() {
  vec3 color = texture(u_gas, gl_FragCoord.xy / u_resolution).rgb;
  color += (hash(gl_FragCoord.xy) - 0.5) / 255.0;
  o_color = vec4(color, 1.0);
}`;

const STAR_VERT = `#version 300 es
in vec3 a_position;
in vec4 a_look;
uniform vec2 u_resolution;
uniform vec2 u_focus;
uniform float u_reach;
uniform float u_pixelRatio;
uniform float u_time;
uniform float u_travel;
uniform float u_streak;
uniform float u_opacity;
uniform vec4 u_shield;
out vec3 v_light;
out vec3 v_shape;
out vec2 v_offset;

const vec3 BLUE   = vec3(0.149, 0.682, 1.000);
const vec3 VIOLET = vec3(0.545, 0.361, 0.965);
const vec3 PINK   = vec3(0.925, 0.282, 0.600);

const float NEAR = 0.1;
const float CYCLE = 100.0;
const float BRIGHTNESS = 0.9;
const float TWINKLE = 0.26;
const float SHIELD_FLOOR = 0.3;

vec3 starColor(float tint) {
  if (tint < 0.60) return mix(vec3(1.0), vec3(0.78, 0.87, 1.0), tint / 0.60);
  if (tint < 0.78) return vec3(1.0, 0.92, 0.82);
  if (tint < 0.88) return mix(vec3(1.0), BLUE, 0.6);
  if (tint < 0.95) return mix(vec3(1.0), VIOLET, 0.6);
  return mix(vec3(1.0), PINK, 0.55);
}

void main() {
  float phase = fract(a_position.z - u_travel / CYCLE);
  float depth = mix(NEAR, 1.0, phase);
  vec2 radial = a_position.xy * u_reach;
  vec2 pixel = u_focus + radial / depth;
  vec2 direction = radial / max(length(radial), 0.001);
  vec2 tail = u_focus + radial / (depth + u_streak);
  float trailLength = length(pixel - tail);
  float size = u_pixelRatio * (4.0 + 12.0 * pow(a_look.x, 3.0));

  vec2 corner = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1));
  v_offset = vec2(mix(-trailLength - size * 0.5, size * 0.5, corner.x), (corner.y - 0.5) * size);
  vec2 vertex = pixel + direction * v_offset.x + vec2(-direction.y, direction.x) * v_offset.y;
  gl_Position = vec4(vertex / u_resolution * 2.0 - 1.0, 0.0, 1.0);

  float fade = smoothstep(0.0, 0.07, phase) * (1.0 - smoothstep(0.92, 1.0, phase));
  float twinkle = 1.0 + TWINKLE * sin(u_time * a_look.w + a_look.z);
  float shield = mix(SHIELD_FLOOR, 1.0, smoothstep(0.55, 1.3, length((pixel - u_shield.xy) / u_shield.zw)));
  float luminosity = a_look.x * mix(1.0, 0.5, phase);

  v_light = starColor(a_look.y) * luminosity * fade * twinkle * shield * BRIGHTNESS * u_opacity;
  v_shape = vec3(size, u_pixelRatio * (0.55 + 0.3 * a_look.x), trailLength);
}`;

const STAR_FRAG = `#version 300 es
precision highp float;
in vec3 v_light;
in vec3 v_shape;
in vec2 v_offset;
out vec4 o_color;

void main() {
  vec2 offset = v_offset - vec2(clamp(v_offset.x, -v_shape.z, 0.0), 0.0);
  float distSq = dot(offset, offset);
  float haloRadius = 0.2 * v_shape.x;
  float core = exp(-distSq / (2.0 * v_shape.y * v_shape.y));
  float halo = 0.14 * exp(-distSq / (2.0 * haloRadius * haloRadius));
  float taper = v_shape.z > 0.0 ? mix(0.1, 1.0, clamp(1.0 + v_offset.x / v_shape.z, 0.0, 1.0)) : 1.0;
  o_color = vec4(v_light * (core + halo) * taper, 1.0);
}`;

type Uniforms = Record<string, WebGLUniformLocation | null>;

let gl: WebGL2RenderingContext | null = null;
let gas: WebGLProgram | null = null;
let blit: WebGLProgram | null = null;
let stars: WebGLProgram | null = null;
let gasUniforms: Uniforms = {};
let blitUniforms: Uniforms = {};
let starUniforms: Uniforms = {};
let screenArray: WebGLVertexArrayObject | null = null;
let starArray: WebGLVertexArrayObject | null = null;
let gasTarget: WebGLFramebuffer | null = null;
let gasTexture: WebGLTexture | null = null;
let gasFloat = false;
let gasSize = [1, 1];
let starCount = 0;
let frameRequest = 0;
let lastFrameTime = 0;
let elapsed = 0;
let onScreen = true;
let navBar: HTMLElement | null = null;
let visibilityObserver: IntersectionObserver | null = null;
let resizeObserver: ResizeObserver | null = null;
let reducedMotion: MediaQueryList | null = null;
let gettingStarted: HTMLAnchorElement | null = null;
let warpTimeout = 0;
let warpStartedAt = 0;
let warpMotionTime = 0;

function compile(type: number, source: string) {
  const shader = gl!.createShader(type)!;
  gl!.shaderSource(shader, source);
  gl!.compileShader(shader);
  if (!gl!.getShaderParameter(shader, gl!.COMPILE_STATUS)) {
    console.error('[HeroNebula]', gl!.getShaderInfoLog(shader));
    gl!.deleteShader(shader);
    return null;
  }
  return shader;
}

function link(vertexSource: string, fragmentSource: string) {
  const vertexShader = compile(gl!.VERTEX_SHADER, vertexSource);
  const fragmentShader = compile(gl!.FRAGMENT_SHADER, fragmentSource);
  if (!vertexShader || !fragmentShader) return null;
  const program = gl!.createProgram()!;
  gl!.attachShader(program, vertexShader);
  gl!.attachShader(program, fragmentShader);
  gl!.linkProgram(program);
  gl!.deleteShader(vertexShader);
  gl!.deleteShader(fragmentShader);
  if (!gl!.getProgramParameter(program, gl!.LINK_STATUS)) {
    console.error('[HeroNebula]', gl!.getProgramInfoLog(program));
    return null;
  }
  return program;
}

function uniforms(program: WebGLProgram, names: string[]) {
  const locations: Uniforms = {};
  for (const name of names) locations[name] = gl!.getUniformLocation(program, `u_${name}`);
  return locations;
}

function random(seed: number) {
  return () => {
    seed = (seed + 0x6d2b79f5) | 0;
    let t = Math.imul(seed ^ (seed >>> 15), 1 | seed);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

function makeStars() {
  const next = random(STAR_SEED);
  const data = new Float32Array(STAR_CAPACITY * STAR_STRIDE);
  for (let i = 0; i < data.length; i += STAR_STRIDE) {
    data[i] = next() * 2 - 1;
    data[i + 1] = next() * 2 - 1;
    data[i + 2] = next();
    data[i + 3] = 0.07 + 0.93 * Math.pow(next(), 4.5);
    data[i + 4] = next();
    data[i + 5] = next() * Math.PI * 2;
    data[i + 6] = 0.5 + 2.2 * next();
  }
  return data;
}

function init(el: HTMLCanvasElement) {
  gl = el.getContext('webgl2', { antialias: false, alpha: false, depth: false, powerPreference: 'low-power' });
  if (!gl) return false;
  gas = link(SCREEN_VERT, GAS_FRAG);
  blit = link(SCREEN_VERT, BLIT_FRAG);
  stars = link(STAR_VERT, STAR_FRAG);
  if (!gas || !blit || !stars) return false;

  gasUniforms = uniforms(gas, ['resolution', 'time', 'opacity', 'shield']);
  blitUniforms = uniforms(blit, ['gas', 'resolution']);
  starUniforms = uniforms(stars, ['resolution', 'focus', 'reach', 'pixelRatio', 'time', 'travel', 'streak', 'opacity', 'shield']);

  screenArray = gl.createVertexArray();

  starArray = gl.createVertexArray();
  gl.bindVertexArray(starArray);
  gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer());
  gl.bufferData(gl.ARRAY_BUFFER, makeStars(), gl.STATIC_DRAW);
  const bytes = STAR_STRIDE * 4;
  const position = gl.getAttribLocation(stars, 'a_position');
  gl.enableVertexAttribArray(position);
  gl.vertexAttribPointer(position, 3, gl.FLOAT, false, bytes, 0);
  gl.vertexAttribDivisor(position, 1);
  const look = gl.getAttribLocation(stars, 'a_look');
  gl.enableVertexAttribArray(look);
  gl.vertexAttribPointer(look, 4, gl.FLOAT, false, bytes, 12);
  gl.vertexAttribDivisor(look, 1);

  gasFloat = !!gl.getExtension('EXT_color_buffer_half_float') || !!gl.getExtension('EXT_color_buffer_float');
  gasTexture = gl.createTexture();
  gl.bindTexture(gl.TEXTURE_2D, gasTexture);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
  gasTarget = gl.createFramebuffer();
  gl.bindFramebuffer(gl.FRAMEBUFFER, gasTarget);
  gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, gasTexture, 0);
  gl.bindFramebuffer(gl.FRAMEBUFFER, null);

  gl.blendFunc(gl.ONE, gl.ONE);
  return true;
}

function fade(start: number, end: number) {
  const t = Math.max(0, Math.min(1, (elapsed - start) / (end - start)));
  return t * t * (3 - 2 * t);
}

function draw() {
  const el = canvas.value;
  if (!gl || !el) return;
  const motionTime = Math.max(0, elapsed - MOTION_START);
  const warp = warping.value ? Math.min(1, (performance.now() - warpStartedAt) / WARP_DURATION) : 0;
  const travel = warping.value
    ? warpMotionTime + (WARP_DURATION / 1000) * (warp + WARP_SPEED * warp ** 3 / 3)
    : motionTime;
  const starOpacity = fade(STAR_FADE_START, STAR_FADE_END);
  if (!showContent.value) navBar?.style.setProperty('--hero-star-opacity', String(starOpacity));
  showContent.value = elapsed >= MOTION_START;
  gl.disable(gl.BLEND);
  gl.bindVertexArray(screenArray);

  gl.bindFramebuffer(gl.FRAMEBUFFER, gasTarget);
  gl.viewport(0, 0, gasSize[0], gasSize[1]);
  gl.useProgram(gas);
  gl.uniform1f(gasUniforms.time, motionTime);
  gl.uniform1f(gasUniforms.opacity, fade(GAS_FADE_START, MOTION_START));
  gl.drawArrays(gl.TRIANGLES, 0, 3);

  gl.bindFramebuffer(gl.FRAMEBUFFER, null);
  gl.viewport(0, 0, el.width, el.height);
  gl.useProgram(blit);
  gl.drawArrays(gl.TRIANGLES, 0, 3);

  gl.enable(gl.BLEND);
  gl.useProgram(stars);
  gl.bindVertexArray(starArray);
  gl.uniform1f(starUniforms.time, motionTime);
  gl.uniform1f(starUniforms.travel, travel);
  gl.uniform1f(starUniforms.streak, 0.4 * warp * warp);
  gl.uniform1f(starUniforms.opacity, starOpacity);
  gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, starCount);
}

function resize() {
  const el = canvas.value;
  if (!gl || !el) return;
  const width = el.clientWidth;
  const height = el.clientHeight;
  const pixelRatio = Math.min(window.devicePixelRatio || 1, MAX_PIXEL_RATIO);
  el.width = Math.round(width * pixelRatio);
  el.height = Math.round(height * pixelRatio);

  gasSize = [Math.max(1, Math.round(width * GAS_SCALE)), Math.max(1, Math.round(height * GAS_SCALE))];
  gl.bindTexture(gl.TEXTURE_2D, gasTexture);
  if (gasFloat) {
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA16F, gasSize[0], gasSize[1], 0, gl.RGBA, gl.HALF_FLOAT, null);
    gl.bindFramebuffer(gl.FRAMEBUFFER, gasTarget);
    gasFloat = gl.checkFramebufferStatus(gl.FRAMEBUFFER) === gl.FRAMEBUFFER_COMPLETE;
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
  }
  if (!gasFloat) {
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, gasSize[0], gasSize[1], 0, gl.RGBA, gl.UNSIGNED_BYTE, null);
  }

  let centerX = width / 2;
  let centerY = 0.38 * height;
  let radiusX = Math.min(0.46 * width, 300);
  let radiusY = 0.2 * height;
  const text = document.querySelector('.VPHomeHero .text');
  const actions = document.querySelector('.VPHomeHero .actions');
  if (text && actions) {
    const bounds = el.getBoundingClientRect();
    const range = document.createRange();
    range.selectNodeContents(text);
    const ink = range.getBoundingClientRect();
    const bottom = actions.getBoundingClientRect().bottom;
    centerX = (ink.left + ink.right) / 2 - bounds.left;
    centerY = (ink.top + bottom) / 2 - bounds.top;
    radiusX = ink.width / 2 + 48;
    radiusY = (bottom - ink.top) / 2 + 32;
  }

  const reach = Math.hypot(Math.max(centerX, width - centerX), Math.max(centerY, height - centerY));
  starCount = Math.min(STAR_CAPACITY, Math.round((4 * reach * reach) / STAR_AREA));

  gl.useProgram(gas);
  gl.uniform2f(gasUniforms.resolution, gasSize[0], gasSize[1]);
  gl.uniform4f(
    gasUniforms.shield,
    (centerX - width / 2) / height,
    (height / 2 - centerY) / height,
    radiusX / height,
    radiusY / height,
  );
  gl.useProgram(blit);
  gl.uniform1i(blitUniforms.gas, 0);
  gl.uniform2f(blitUniforms.resolution, el.width, el.height);
  gl.useProgram(stars);
  gl.uniform2f(starUniforms.resolution, el.width, el.height);
  gl.uniform2f(starUniforms.focus, centerX * pixelRatio, (height - centerY) * pixelRatio);
  gl.uniform1f(starUniforms.reach, reach * pixelRatio);
  gl.uniform1f(starUniforms.pixelRatio, pixelRatio);
  gl.uniform4f(
    starUniforms.shield,
    centerX * pixelRatio,
    (height - centerY) * pixelRatio,
    radiusX * pixelRatio,
    radiusY * pixelRatio,
  );
  draw();
}

function animating() {
  return onScreen && !reducedMotion?.matches;
}

function frame(now: number) {
  const delta = Math.max(0, (now - lastFrameTime) / 1000);
  elapsed += elapsed < MOTION_START ? delta : Math.min(delta, 0.1);
  lastFrameTime = now;
  draw();
  frameRequest = animating() ? requestAnimationFrame(frame) : 0;
}

function startIfIdle() {
  if (frameRequest || !animating()) return;
  lastFrameTime = performance.now();
  frameRequest = requestAnimationFrame(frame);
}

function syncMotionPreference() {
  if (reducedMotion?.matches) {
    cancelAnimationFrame(frameRequest);
    frameRequest = 0;
    elapsed = Math.max(elapsed, MOTION_START);
    draw();
  } else {
    startIfIdle();
  }
}

function enterWarp(event: MouseEvent) {
  if (event.defaultPrevented || event.button !== 0 || event.metaKey || event.ctrlKey || event.shiftKey || event.altKey) return;
  if (!gettingStarted || gettingStarted.hasAttribute('target') || gettingStarted.hasAttribute('download')) return;

  event.preventDefault();
  if (warping.value) return;
  const href = gettingStarted.href;
  if (reducedMotion?.matches || !gl || gl.isContextLost()) {
    void router.go(href);
    return;
  }

  elapsed = Math.max(elapsed, MOTION_START);
  warpStartedAt = performance.now();
  warpMotionTime = Math.max(0, elapsed - MOTION_START);
  warping.value = true;
  warpTimeout = window.setTimeout(async () => {
    warpTimeout = 0;
    await router.go(href);
    await nextTick();
    if (router.route.path !== new URL(href).pathname || reducedMotion?.matches) return;

    document.querySelectorAll('.VPContent, .VPSidebar, .VPLocalNav').forEach((el) => {
      el.animate([{ opacity: 0 }, { opacity: 1 }], {
        duration: 800,
        easing: 'ease-out',
      });
    });
  }, WARP_DURATION);
  startIfIdle();
}

onMounted(() => {
  const el = canvas.value;
  if (!el || !init(el)) {
    showContent.value = true;
    return;
  }

  navBar = document.querySelector<HTMLElement>('.VPNavBar');
  reducedMotion = window.matchMedia('(prefers-reduced-motion: reduce)');
  reducedMotion.addEventListener('change', syncMotionPreference);
  gettingStarted = document.querySelector<HTMLAnchorElement>('.VPHomeHero .actions a.brand');
  gettingStarted?.classList.add('vp-raw');
  gettingStarted?.addEventListener('click', enterWarp);

  visibilityObserver = new IntersectionObserver(([entry]) => {
    onScreen = entry.isIntersecting;
    startIfIdle();
  });
  visibilityObserver.observe(el);

  resizeObserver = new ResizeObserver(resize);
  resizeObserver.observe(el);
  const hero = document.querySelector('.VPHomeHero');
  if (hero) resizeObserver.observe(hero);

  if (reducedMotion.matches) elapsed = MOTION_START;
  resize();
  el.classList.add('ready');
  startIfIdle();
});

onBeforeUnmount(() => {
  clearTimeout(warpTimeout);
  gettingStarted?.removeEventListener('click', enterWarp);
  gettingStarted?.classList.remove('vp-raw');
  navBar?.style.removeProperty('--hero-star-opacity');
  cancelAnimationFrame(frameRequest);
  frameRequest = 0;
  visibilityObserver?.disconnect();
  resizeObserver?.disconnect();
  reducedMotion?.removeEventListener('change', syncMotionPreference);
  gl?.getExtension('WEBGL_lose_context')?.loseContext();
  gl = null;
});
</script>

<template>
  <div class="hero-nebula" :class="{ 'show-content': showContent, warping }" aria-hidden="true">
    <canvas ref="canvas" />
  </div>
  <Teleport v-if="warping" to="body">
    <div class="warp-fade" :style="{ animationDuration: `${WARP_DURATION}ms` }" aria-hidden="true" />
  </Teleport>
</template>

<style scoped>
.warp-fade {
  position: fixed;
  inset: 0;
  z-index: calc(var(--vp-z-index-nav) - 1);
  background: var(--vp-c-bg);
  pointer-events: none;
  animation: warp-fade ease-in-out both;
}

@keyframes warp-fade {
  0%, 45% { opacity: 0; }
  85%, 100% { opacity: 1; }
}

.hero-nebula {
  grid-area: 1 / 1;
  position: relative;
  overflow: hidden;
  pointer-events: none;
  -webkit-mask-image: linear-gradient(to bottom, #000 0%, #000 72%, transparent 100%);
  mask-image: linear-gradient(to bottom, #000 0%, #000 72%, transparent 100%);
}

canvas {
  position: absolute;
  inset: 0;
  display: block;
  width: 100%;
  height: 100%;
  visibility: hidden;
}

canvas.ready {
  visibility: visible;
}
</style>
