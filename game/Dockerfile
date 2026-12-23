FROM python:3.13-slim
WORKDIR /site
COPY demo/index.html ./
COPY demo/adapters/*.js ./adapters/
COPY demo/public/ ./public/
USER 65534:65534
EXPOSE 7860
CMD ["python", "-m", "http.server", "7860", "--bind", "0.0.0.0"]
