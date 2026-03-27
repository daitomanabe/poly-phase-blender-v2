import { useEffect, useRef } from 'react';

/**
 * Runs a callback on every requestAnimationFrame while the component is mounted.
 * Used for visual updates such as ConcentricRings animation.
 */
export function useAnimationFrame(callback: (deltaMs: number) => void) {
  const callbackRef = useRef(callback);
  const frameRef = useRef<number>(0);
  const prevTimeRef = useRef<number>(0);

  // Keep callback ref current without re-triggering the effect
  callbackRef.current = callback;

  useEffect(() => {
    const tick = (timeMs: number) => {
      if (prevTimeRef.current > 0) {
        const delta = timeMs - prevTimeRef.current;
        callbackRef.current(delta);
      }
      prevTimeRef.current = timeMs;
      frameRef.current = requestAnimationFrame(tick);
    };

    frameRef.current = requestAnimationFrame(tick);

    return () => {
      cancelAnimationFrame(frameRef.current);
    };
  }, []);
}
