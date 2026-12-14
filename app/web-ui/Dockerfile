# Web UI: static files served by unprivileged nginx on 8080, /api proxied to the gateway.
FROM nginxinc/nginx-unprivileged:1.31.7-alpine
COPY nginx.conf /etc/nginx/conf.d/default.conf
COPY index.html app.js style.css /usr/share/nginx/html/
# Jenkins passes the image tag, so the page footer shows which build is running.
ARG VERSION=dev
USER root
RUN echo "$VERSION" > /usr/share/nginx/html/version.txt
USER 101
EXPOSE 8080
