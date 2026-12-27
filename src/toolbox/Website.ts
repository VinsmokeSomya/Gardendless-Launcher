// SPDX-License-Identifier: Apache-2.0
// The makers' Almanac is a part of their website, where each plant has a page of its own. This stands in for that website: it knows which page is shown and what is on it.
import { computed, h, reactive, type FunctionalComponent } from 'vue';

export const FIRST = '/en/almanac/plants.html';
export const place = reactive({ path: FIRST });
export const pages: { find: (path: string) => object } = { find: () => ({}) };   // set by Almanac.vue
export const visit = (path: string) => { place.path = path; };

const shown = computed(() => pages.find(place.path));
export const usePageFrontmatter = () => shown;
export const useRoute = () => reactive({ path: place.path, query: {}, hash: '' });
export const useRouter = () => ({ replace: () => {} });
export const ClientOnly: FunctionalComponent = (_, { slots }) => slots.default?.();
export const RouterLink: FunctionalComponent<{ to: string }> = ({ to }, { slots }) => h('a', { href: to }, slots.default?.());   // Shell.vue hears the click
RouterLink.props = ['to'];
