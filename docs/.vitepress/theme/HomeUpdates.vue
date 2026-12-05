<script setup lang="ts">
import alpineTerrain from './assets/examples/alpine-terrain.webp'
import tetrisEffect from './assets/examples/tetris-effect.webp'

const examples = [
  {
    title: 'Alpine terrain',
    description: 'Snow traces the ridgelines as distant peaks fade into the morning haze.',
    image: alpineTerrain,
    alt: 'Snow-covered peaks beneath a pastel sky, with layers of mountains fading into the distance',
  },
  {
    // Gameplay reference from the official gallery: https://tetriseffect.game/connected/media/
    title: 'Tetris Effect: Connected',
    description: 'Game reference from the Pharaoh’s Code stage, where a neon pyramid frames the playfield.',
    image: tetrisEffect,
    alt: 'A Tetris piece drops onto a stack of cyan blocks inside a glowing triangular frame',
  },
]

const releases = [
  { version: '0.4.0', title: 'CMake integration', date: '2026-10-02', displayDate: 'Oct 02, 2026' },
  { version: '0.3.0', title: '2D canvas rendering', date: '2026-09-25', displayDate: 'Sep 25, 2026' },
  { version: '0.2.0', title: 'Shadows for custom shaders', date: '2026-09-16', displayDate: 'Sep 16, 2026' },
  { version: '0.1.0', title: 'Dynamic mesh attributes', date: '2026-09-01', displayDate: 'Sep 01, 2026' },
]

const articles = [
  { title: 'What a roughness map does to a reflection', date: '2026-11-19', displayDate: 'Nov 19, 2026' },
  { title: 'Drawing text over a 3D scene', date: '2026-10-22', displayDate: 'Oct 22, 2026' },
  { title: 'A first pass at shadow mapping', date: '2026-10-08', displayDate: 'Oct 08, 2026' },
  { title: 'Rendering a crowd with instanced meshes', date: '2026-09-17', displayDate: 'Sep 17, 2026' },
]
</script>

<template>
  <div class="updates">
    <section aria-labelledby="examples-title">
      <div class="section-heading">
        <h2 id="examples-title">Examples</h2>
        <a class="more">All examples <span class="vpi-arrow-right" aria-hidden="true" /></a>
      </div>
      <div class="examples-grid">
        <figure v-for="example in examples" :key="example.title">
          <img :src="example.image" :alt="example.alt" loading="lazy" decoding="async" />
          <figcaption>
            <h3>{{ example.title }}</h3>
            <p>{{ example.description }}</p>
          </figcaption>
        </figure>
      </div>
    </section>

    <div class="feeds">
      <section aria-labelledby="changelog-title">
        <div class="section-heading">
          <h2 id="changelog-title">Changelog</h2>
          <a class="more">All releases <span class="vpi-arrow-right" aria-hidden="true" /></a>
        </div>
        <ul>
          <li v-for="release in releases" :key="release.version">
            <a class="entry">
              <span class="version">v{{ release.version }}</span>
              <span>{{ release.title }}</span>
              <time :datetime="release.date">{{ release.displayDate }}</time>
            </a>
          </li>
        </ul>
      </section>
      <section aria-labelledby="articles-title">
        <div class="section-heading">
          <h2 id="articles-title">Articles</h2>
          <a class="more">All articles <span class="vpi-arrow-right" aria-hidden="true" /></a>
        </div>
        <ul>
          <li v-for="article in articles" :key="article.title">
            <a class="entry">
              <span>{{ article.title }}</span>
              <time :datetime="article.date">{{ article.displayDate }}</time>
            </a>
          </li>
        </ul>
      </section>
    </div>
  </div>
</template>

<style scoped>
:global(.VPHomeFeatures:has(+ .updates)) {
  display: none;
}

.updates {
  position: relative;
  width: 100%;
  max-width: 1280px;
  margin: clamp(36px, 5vw, 64px) auto 0;
  padding-inline: 24px;
}

.section-heading {
  display: flex;
  align-items: baseline;
  justify-content: space-between;
  gap: 12px;
  padding-top: 20px;
  margin-bottom: 18px;
  border-top: 1px solid var(--vp-c-divider);
}

h2 {
  font-size: 21px;
  font-weight: 600;
  letter-spacing: -0.025em;
  line-height: 1.35;
}

.more {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  font-size: 13px;
  font-weight: 550;
  color: var(--vp-c-brand-1);
}

.more:hover {
  text-decoration: underline;
  text-underline-offset: 3px;
}

.examples-grid, .feeds {
  display: grid;
  grid-template-columns: minmax(0, 1fr);
  gap: 16px;
}

.examples-grid figure {
  margin: 0;
  padding: 10px;
  border: 1px solid rgb(255 255 255 / 8%);
  border-radius: 16px;
  background: rgb(255 255 255 / 4%);
  transition: border-color 150ms ease;
}

.examples-grid figure:hover {
  border-color: rgb(255 255 255 / 24%);
}

.examples-grid img {
  display: block;
  width: 100%;
  aspect-ratio: 16 / 10;
  object-fit: cover;
  border-radius: 8px;
}

figcaption {
  padding: 14px 6px 8px;
}

h3 {
  font-size: 17px;
  font-weight: 600;
  line-height: 1.4;
}

figcaption p {
  display: -webkit-box;
  -webkit-box-orient: vertical;
  -webkit-line-clamp: 2;
  line-clamp: 2;
  overflow: hidden;
  margin-top: 5px;
  font-size: 14px;
  line-height: 1.55;
  color: var(--vp-c-text-2);
}

.feeds {
  margin-top: clamp(36px, 5vw, 64px);
  gap: 36px;
}

.feeds .section-heading {
  margin-bottom: 5px;
}

.feeds li + li {
  border-top: 1px solid var(--vp-c-divider);
}

.entry {
  display: flex;
  align-items: baseline;
  gap: 12px;
  padding-block: 15px;
  font-size: 14px;
  line-height: 1.5;
  font-weight: 500;
}

.entry:hover, .examples-grid figure:hover h3 {
  color: var(--vp-c-brand-1);
}

.version, time {
  flex: none;
  font-family: var(--vp-font-family-mono);
  font-size: 11px;
  white-space: nowrap;
}

.version {
  color: var(--vp-c-brand-1);
}

time {
  margin-left: auto;
  color: var(--vp-c-text-2);
  font-weight: 400;
}

@media (min-width: 640px) {
  .updates { padding-inline: 48px; }
  .examples-grid { grid-template-columns: repeat(2, minmax(0, 1fr)); }
}

@media (min-width: 960px) {
  .updates { padding-inline: 64px; }
  .examples-grid { grid-template-columns: repeat(4, minmax(0, 1fr)); }
  .feeds { grid-template-columns: repeat(2, minmax(0, 1fr)); }
}
</style>
