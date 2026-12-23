<script setup lang="ts">
import { useData, withBase } from 'vitepress'

const { frontmatter } = useData()
const dateFormat = new Intl.DateTimeFormat('en-US', {
  month: 'long',
  day: 'numeric',
  year: 'numeric',
  timeZone: 'UTC',
})
</script>

<template>
  <main class="article-layout">
    <article aria-labelledby="article-title">
      <header>
        <a :href="withBase('/#articles')" class="back-link"><span aria-hidden="true">←</span> Back</a>
        <h1 id="article-title">{{ frontmatter.title }}</h1>
        <time :datetime="frontmatter.date">{{ dateFormat.format(new Date(frontmatter.date)) }}</time>
      </header>
      <Content class="vp-doc article-body" />
    </article>
  </main>
</template>

<style scoped>
.article-layout {
  max-width: 760px;
  margin-inline: auto;
  padding: clamp(40px, 7vw, 88px) 24px clamp(64px, 8vw, 112px);
}

header {
  padding-bottom: 28px;
  border-bottom: 1px solid var(--vp-c-divider);
}

.back-link {
  display: inline-flex;
  gap: 8px;
  align-items: center;
  color: var(--vp-c-brand-1);
  font-size: 14px;
  font-weight: 600;
}

.back-link:hover {
  text-decoration: underline;
}

h1 {
  margin: 24px 0 16px;
  font-size: 30px;
  line-height: 1.25;
  font-weight: 700;
  text-wrap: balance;
}

@media (min-width: 768px) {
  h1 {
    font-size: 36px;
  }
}

time {
  color: var(--vp-c-text-2);
  font-family: var(--vp-font-family-mono);
  font-size: 12px;
}

.article-body {
  margin-top: 28px;
  letter-spacing: 0.012em;
}

.article-body :deep(h2) {
  margin-top: 36px;
  padding-top: 0;
  border: 0;
}

.article-body :deep(:is(h2, h3, h4, h5, h6)) {
  letter-spacing: normal;
}

.article-body :deep(h2 .header-anchor) {
  top: 0;
}

.article-body :deep(mjx-container[display="true"]) {
  overflow-x: auto;
}

.article-body :deep(.footnotes) {
  margin: 48px 0 0;
  border-top: 1px solid var(--vp-c-divider);
  padding: 16px 0 0 1.25em;
  color: var(--vp-c-text-2);
  font-size: 0.875rem;
  line-height: 1.5;
  letter-spacing: normal;
}

.article-body :deep(.footnotes li + li) {
  margin-top: 4px;
}
</style>
