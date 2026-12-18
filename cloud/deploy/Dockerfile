FROM python:3.12-slim
WORKDIR /app
COPY pyproject.toml .
COPY fleetcloud fleetcloud
RUN pip install --no-cache-dir .
CMD ["python", "-m", "fleetcloud.worker"]
