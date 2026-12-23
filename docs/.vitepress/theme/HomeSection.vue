<script setup lang="ts">
defineProps<{
  heading: string
  action?: string
  href?: string
}>()
</script>

<template>
  <section class="home-section" :aria-label="heading">
    <header>
      <h2>{{ heading }}</h2>
      <slot name="action">
        <a v-if="href" :href="href" class="action">
          {{ action }} <span aria-hidden="true">→</span>
        </a>
      </slot>
    </header>
    <slot />
  </section>
</template>

<style scoped>
.home-section {
  border-top: 1px solid var(--vp-c-divider);
}

header {
  display: flex;
  align-items: baseline;
  justify-content: space-between;
  gap: 12px;
  padding-block: 20px;
}

h2 {
  font-size: 21px;
  line-height: 28px;
  font-weight: 600;
  letter-spacing: -0.025em;
}

.action {
  display: inline-flex;
  align-items: center;
  gap: 8px;
  color: var(--vp-c-brand-1);
  font-size: 13px;
  font-weight: 600;
}

a.action:hover {
  text-decoration: underline;
}
</style>
