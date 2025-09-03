// Stream state variables
let streamWidth = 0;
let streamHeight = 0;
let canvasInitialized = false;
const reconnectDelay = 2000;

// DOM Elements
const canvas = document.getElementById('videoCanvas');
const ctx = canvas.getContext('2d');
const statusDiv = document.getElementById('status');
const fpsSpan = document.getElementById('fps');
const frameCountSpan = document.getElementById('frameCount');
const latencySpan = document.getElementById('latency');
const bandwidthSpan = document.getElementById('bandwidth');

// Stream state
let eventSource = null;
let frameCount = 0;
let fpsCounter = 0;
let lastFpsUpdate = Date.now();
let totalBytes = 0;
let lastBandwidthUpdate = Date.now();

// Update status display
function updateStatus(message, className) {
    statusDiv.textContent = message;
    statusDiv.className = 'status ' + className;
}

// Process incoming frame data
function processFrame(frameData) {
    // Auto-resize canvas on first frame or if dimensions change
    if (frameData.width && frameData.height) {
        if (!canvasInitialized || streamWidth !== frameData.width || streamHeight !== frameData.height) {
            streamWidth = frameData.width;
            streamHeight = frameData.height;
            canvas.width = streamWidth;
            canvas.height = streamHeight;
            
            if (!canvasInitialized) {
                canvasInitialized = true;
                console.log(`Canvas initialized to ${streamWidth}x${streamHeight}`);
                
                // Update canvas CSS to maintain aspect ratio
                canvas.style.maxWidth = '100%';
                canvas.style.height = 'auto';
            } else {
                console.log(`Canvas resized to ${streamWidth}x${streamHeight}`);
            }
        }
    }
    
    // Create image from base64 data
    const img = new Image();
    img.onload = function() {
        // Draw frame to canvas
        ctx.drawImage(img, 0, 0, canvas.width, canvas.height);
        
        // Update frame counter
        frameCount = frameData.sequence;
        frameCountSpan.textContent = frameCount;
        
        // Calculate FPS
        const now = Date.now();
        fpsCounter++;
        if (now - lastFpsUpdate > 1000) {
            fpsSpan.textContent = fpsCounter;
            fpsCounter = 0;
            lastFpsUpdate = now;
        }
        
        // Calculate latency
        const latency = now - frameData.timestamp;
        latencySpan.textContent = latency + 'ms';
        
        // Calculate bandwidth
        totalBytes += frameData.size * 1.33; // Account for base64 overhead
        if (now - lastBandwidthUpdate > 1000) {
            const bandwidth = Math.round(totalBytes / 1024);
            bandwidthSpan.textContent = bandwidth + ' KB/s';
            totalBytes = 0;
            lastBandwidthUpdate = now;
        }
    };
    
    img.onerror = function() {
        console.error('Failed to load frame image');
    };
    
    img.src = 'data:image/jpeg;base64,' + frameData.data;
}

// Connect to the stream
function connectStream() {
    // Close existing connection if any
    if (eventSource) {
        eventSource.close();
    }
    
    updateStatus('Connecting to stream...', 'reconnecting');
    eventSource = new EventSource('/stream');
    
    // Connection opened
    eventSource.onopen = function() {
        console.log('Stream connection opened');
        updateStatus('Connected - Waiting for video...', 'connected');
    };
    
    // Handle connection event
    eventSource.addEventListener('connected', function(e) {
        try {
            const data = JSON.parse(e.data);
            updateStatus('Stream started: ' + data.message, 'connected');
        } catch (err) {
            console.error('Error parsing connected event:', err);
        }
    });
    
    // Handle frame events
    eventSource.addEventListener('frame', function(e) {
        try {
            const frameData = JSON.parse(e.data);
            processFrame(frameData);
            
            // Update status once streaming starts
            if (canvasInitialized && statusDiv.textContent.includes('Waiting')) {
                updateStatus('Streaming live video', 'connected');
            }
        } catch (err) {
            console.error('Error processing frame:', err);
        }
    });
    
    // Handle stream end
    eventSource.addEventListener('ended', function(e) {
        console.log('Stream ended');
        updateStatus('Stream ended', 'disconnected');
    });
    
    // Handle errors
    eventSource.onerror = function(e) {
        console.error('Stream connection error:', e);
        updateStatus('Connection lost - Attempting to reconnect...', 'reconnecting');
        
        // Close the connection
        if (eventSource.readyState === EventSource.CLOSED) {
            // Attempt to reconnect after delay
            setTimeout(() => {
                connectStream();
            }, reconnectDelay);
        }
    };
}

// Handle page visibility changes
document.addEventListener('visibilitychange', function() {
    if (document.visibilityState === 'visible') {
        // Page became visible
        if (!eventSource || eventSource.readyState === EventSource.CLOSED) {
            console.log('Page visible, reconnecting to stream...');
            connectStream();
        }
    } else {
        // Page became hidden
        console.log('Page hidden');
    }
});

// Start streaming when page loads
window.addEventListener('load', function() {
    console.log('Page loaded, connecting to stream...');
    
    // Set initial canvas placeholder size
    canvas.width = 640;
    canvas.height = 480;
    canvas.style.maxWidth = '100%';
    canvas.style.height = 'auto';
    
    // Display loading message on canvas
    ctx.fillStyle = '#333';
    ctx.fillRect(0, 0, canvas.width, canvas.height);
    ctx.fillStyle = '#888';
    ctx.font = '20px Arial';
    ctx.textAlign = 'center';
    ctx.fillText('Waiting for video stream...', canvas.width / 2, canvas.height / 2);
    
    connectStream();
});

// Clean up on page unload
window.addEventListener('beforeunload', function() {
    if (eventSource) {
        eventSource.close();
    }
});