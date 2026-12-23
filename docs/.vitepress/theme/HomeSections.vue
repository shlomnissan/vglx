<script setup lang="ts">
import HomeSection from './HomeSection.vue'
import HomeEntryList from './HomeEntryList.vue'

const repository = 'https://github.com/shlomnissan/vglx'
const releases = [
  { version: 'v0.4.0', title: 'CMake integration', date: '2026-10-02' },
  { version: 'v0.3.0', title: '2D canvas rendering', date: '2026-09-25' },
  { version: 'v0.2.0', title: 'Shadows for custom shaders', date: '2026-09-16' },
  { version: 'v0.1.0', title: 'Dynamic mesh attributes', date: '2026-09-01' },
].map(release => ({ ...release, href: `${repository}/releases/tag/${release.version}` }))

const articles = [
  {
    title: 'Reverse-Z is the Perfect Hack',
    date: '2026-06-30',
    href: '/articles/reverse-z-perfect-hack',
  },
]
</script>

<template>
  <div class="home-sections">
    <HomeSection class="examples" heading="Examples" action="All examples" :href="`${repository}/tree/main/examples/scenes`">
      <article class="example-card">
        <div class="thumbnail" aria-hidden="true"></div>
        <div class="caption">
          <h3>Alpine terrain</h3>
          <p>Snow traces the ridgelines as distant peaks fade into the morning haze.</p>
        </div>
      </article>
    </HomeSection>

    <HomeSection heading="Changelog" action="All releases" :href="`${repository}/releases`">
      <HomeEntryList :entries="releases" />
    </HomeSection>

    <HomeSection id="articles" heading="Articles">
      <template #action>
        <a class="rss-link" href="/rss.xml" type="application/rss+xml" aria-label="Articles RSS feed">
          <svg viewBox="0 0 16 16" width="13" height="13" fill="none" aria-hidden="true">
            <path d="M2 2a12 12 0 0 1 12 12M2 6.5A7.5 7.5 0 0 1 9.5 14" stroke="currentColor" stroke-width="1.5" />
            <circle cx="3" cy="13" r="1.25" fill="currentColor" />
          </svg>
          RSS
        </a>
      </template>
      <HomeEntryList :entries="articles" />
    </HomeSection>
  </div>
</template>

<style scoped>
.home-sections {
  display: grid;
  grid-template-columns: minmax(0, 1fr);
  gap: 40px;
  margin-inline: auto;
  width: 100%;
  max-width: 1280px;
  padding: 32px clamp(24px, 5vw, 64px) 80px;
}

.examples {
  grid-column: 1 / -1;
}

.rss-link {
  display: inline-flex;
  align-items: center;
  gap: 7px;
  color: var(--vp-c-brand-1);
  font: 600 12px/24px var(--vp-font-family-mono);
  letter-spacing: 0.06em;
}

.rss-link:hover {
  text-decoration: underline;
}

.example-card {
  width: 100%;
  max-width: 276px;
  padding: 10px;
  border: 1px solid var(--vp-c-divider);
  border-radius: 16px;
  background: var(--vp-c-bg-soft);
}

.thumbnail {
  aspect-ratio: 1;
  border-radius: 8px;
  background: #525256;
}

.caption {
  padding: 14px 6px 10px;
}

.caption h3 {
  font-size: 17px;
  font-weight: 600;
  line-height: 24px;
}

.caption p {
  margin-top: 6px;
  color: var(--vp-c-text-2);
  font-size: 14px;
  line-height: 21px;
}

@media (min-width: 768px) {
  .home-sections {
    grid-template-columns: repeat(2, minmax(0, 1fr));
    gap: 56px 36px;
    padding-bottom: 40px;
  }
}
</style>
