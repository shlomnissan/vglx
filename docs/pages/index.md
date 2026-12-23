---
# https://vitepress.dev/reference/default-theme-home-page
layout: home
markdownStyles: false

hero:
  text: Real-Time 3D<br/>Graphics Engine
  tagline: Built for performance in modern C++.<br/>Runs natively on Windows, macOS and Linux.
  actions:
    - theme: brand
      text: Getting Started
      link: /manual/
    - theme: alt
      text: Reference
      link: /reference/
---

<script setup>
import HomeSections from '../.vitepress/theme/HomeSections.vue'
</script>

<HomeSections />
