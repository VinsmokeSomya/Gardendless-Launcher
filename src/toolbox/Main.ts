// SPDX-License-Identifier: Apache-2.0
import { createApp } from 'vue';
import { createI18n } from 'vue-i18n';
import Antd from 'ant-design-vue';
import 'ant-design-vue/dist/reset.css';
import './Toolbox.css';
import Shell from './Shell.vue';
import { RouterLink } from './Website';

const app = createApp(Shell).component('RouterLink', RouterLink);
app.config.globalProperties.$isDarkMode = true;   // the makers' tools ask their website for this
app.provide('i18nLanguage', 'en');
app.use(createI18n({ legacy: false, locale: 'en' })).use(Antd).mount('#app');
