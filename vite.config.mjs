import vue from '@vitejs/plugin-vue'
export default {plugins:[vue()],build:{outDir:'out/v5',commonjsOptions:{include:[/akari-core/,/node_modules/]},
 rollupOptions:{output:{entryFileNames:'app.js',assetFileNames:'app.[ext]'}}}}
