import {speechServer} from "./whisper-server.js";
import { assistantServer } from "./nova-server.js";
import { defineConfig } from "vite";

export default defineConfig({
  plugins: [
    {name:"local-whisper",configureServer:speechServer,configurePreviewServer:speechServer},
    {
      name: "local-nova",
      configureServer: assistantServer,
      configurePreviewServer: assistantServer,
    },
  ],
  server: {
    fs: {
      // Preserve Vite's default exclusions alongside private microphone takes.
      deny: [
        ".env",
        ".env.*",
        "*.{crt,pem,key,p12,pfx,cer,der}",
        ".npmrc",
        ".yarnrc.yml",
        "**/.git/**",
        "**/data/**",
      ],
    },
    watch: { ignored: ["**/data/**"] },
  },
});

