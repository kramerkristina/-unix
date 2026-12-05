FROM node:22-alpine

WORKDIR /app
COPY package*.json ./
RUN npm ci --omit=dev

ARG APP
COPY ${APP}.js ./app.js
CMD ["node", "app.js"]
