<script setup lang="ts">
interface Entry {
  title: string
  date: string
  version?: string
  href?: string
}

defineProps<{ entries: Entry[] }>()

const dateFormat = new Intl.DateTimeFormat('en-US', {
  month: 'short',
  day: '2-digit',
  year: 'numeric',
  timeZone: 'UTC',
})
</script>

<template>
  <ul class="entries">
    <li v-for="entry in entries" :key="entry.title">
      <component :is="entry.href ? 'a' : 'div'" :href="entry.href" class="entry">
        <span v-if="entry.version" class="version">{{ entry.version }}</span>
        <span class="title">{{ entry.title }}</span>
        <time :datetime="entry.date">{{ dateFormat.format(new Date(entry.date)) }}</time>
      </component>
    </li>
  </ul>
</template>

<style scoped>
.entries {
  margin-top: -12px;
}

li + li {
  border-top: 1px solid var(--vp-c-divider);
}

.entry {
  display: flex;
  align-items: baseline;
  gap: 12px;
  padding-block: 15px;
  font-size: 14px;
  line-height: 21px;
  font-weight: 600;
}

a.entry:hover .title {
  color: var(--vp-c-brand-1);
}

.version, time {
  flex-shrink: 0;
  font-family: var(--vp-font-family-mono);
  font-size: 11px;
}

.version {
  color: var(--vp-c-brand-1);
}

time {
  margin-left: auto;
  color: var(--vp-c-text-2);
  font-weight: 400;
}
</style>
