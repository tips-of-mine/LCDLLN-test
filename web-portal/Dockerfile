# LCDLLN — portail web (Next.js standalone)
FROM node:20-alpine AS deps
# argon2 : compilation native si aucun prebuild ne convient (node-gyp exige Python + toolchain).
RUN apk add --no-cache libc6-compat python3 make g++
ENV PYTHON=/usr/bin/python3
WORKDIR /app
COPY package.json package-lock.json* ./
# L’image node peut avoir NODE_ENV=production : npm omettrait les devDependencies (@types/*, typescript) requis pour next build.
ENV NODE_ENV=development
RUN if [ -f package-lock.json ]; then npm ci; else npm install; fi

FROM node:20-alpine AS builder
WORKDIR /app
ENV NEXT_TELEMETRY_DISABLED=1
COPY --from=deps /app/node_modules ./node_modules
COPY . .
# Next ne crée pas public/ s’il manque dans le contexte ; le stage runner COPY exige ce répertoire.
RUN mkdir -p public
RUN npm run build

FROM node:20-alpine AS runner
WORKDIR /app
ENV NODE_ENV=production
ENV NEXT_TELEMETRY_DISABLED=1
RUN addgroup --system --gid 1001 nodejs && adduser --system --uid 1001 nextjs
COPY --from=builder /app/public ./public
COPY --from=builder --chown=nextjs:nodejs /app/.next/standalone ./
COPY --from=builder --chown=nextjs:nodejs /app/.next/static ./.next/static
COPY --from=builder --chown=nextjs:nodejs /app/email-templates ./email-templates
# Images des actualités : volume Docker nommé monté ici (docker-compose.yml). Le dossier
# existe dans l'image avec le bon propriétaire, que Docker recopie à la création du volume.
RUN mkdir -p /data/news-images && chown nextjs:nodejs /data/news-images
ENV NEWS_IMAGES_DIR=/data/news-images
USER nextjs
EXPOSE 3000
ENV PORT=3000
ENV HOSTNAME=0.0.0.0
CMD ["node", "server.js"]
