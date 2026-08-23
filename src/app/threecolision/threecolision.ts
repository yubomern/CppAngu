// src/app/threecolision.ts

import { Component, OnInit, ElementRef, ViewChild, HostListener } from "@angular/core";
import * as THREE from 'three';
import { GLTFLoader } from 'three/examples/jsm/loaders/GLTFLoader';

@Component({
  selector: 'app-threecolision',
  templateUrl: './threecolision.html',
  styleUrls: ['./threecolision.scss']
})
export class Threecolision implements OnInit {
  @ViewChild('canvas', { static: true }) canvasRef!: ElementRef<HTMLCanvasElement>;

  private scene!: THREE.Scene;
  private camera!: THREE.PerspectiveCamera;
  private renderer!: THREE.WebGLRenderer;
  private controlSquare!: THREE.Mesh; // Square for control
  private collisionSquare1!: THREE.Mesh; // First collision square
  private collisionSquare2!: THREE.Mesh; // Second collision square
  private glbObject!: THREE.Group | undefined;

  // Movement speed
  private moveSpeed: number = 0.1;


  // zones  = 
  private  zone :any[] = [
    {
      glbPath: 'garage1.glb',
      isHuman: false,
      position: { x: -10, y: 0, z: 25 },
      scale: 1,
      physics: false,
      mass: 0,
      colliderType: 'mesh',
      collisionSize: { width: 18, height: 8, depth: 12 }
    },

  ] ;
  


  private handleZone() :void  {
    this.zone.forEach(zone => {
      const loader = new GLTFLoader();
    });
  }

  ngOnInit() {
    this.initThree();
    this.loadGLB();
    this.animate();
  }

  private initThree() {
    this.scene = new THREE.Scene();
    this.camera = new THREE.PerspectiveCamera(75, window.innerWidth / window.innerHeight, 0.1, 1000);
    this.renderer = new THREE.WebGLRenderer({ canvas: this.canvasRef.nativeElement, alpha: true });
    this.renderer.setSize(window.innerWidth, window.innerHeight);
    this.renderer.setClearColor(0x000000, 0); // Set transparent background

    // Create control square
    const controlGeometry = new THREE.BoxGeometry(1, 1, 1);
    const controlMaterial = new THREE.MeshBasicMaterial({ color: 0x00ff00 });
    this.controlSquare = new THREE.Mesh(controlGeometry, controlMaterial);
    this.scene.add(this.controlSquare);

    // Create two squares for collision testing
    const collisionMaterial = new THREE.MeshBasicMaterial({ color: 0xff0000 });
    
    this.collisionSquare1 = new THREE.Mesh(controlGeometry, collisionMaterial);
    this.collisionSquare1.position.set(-2, 0, 0); // Position the first collision square
    this.scene.add(this.collisionSquare1);
    
    this.collisionSquare2 = new THREE.Mesh(controlGeometry, collisionMaterial);
    this.collisionSquare2.position.set(2, 0, 0); // Position the second collision square
    this.scene.add(this.collisionSquare2);

    this.camera.position.z = 5;

    window.addEventListener('resize', () => this.onWindowResize());
  }

  private loadGLB() {
    const loader = new GLTFLoader();
    loader.load('assets/garage1.glb', (gltf: any) => {
      this.glbObject = gltf.scene;
      this.scene.add(this.glbObject!);
    }, undefined, (error) => {
      console.error('An error occurred while loading the GLB file:', error);
    });
  }

  private animate() {
    requestAnimationFrame(() => this.animate());
    this.checkCollision();
    this.renderer.render(this.scene, this.camera);
  }

  private checkCollision() {
    const controlBox = new THREE.Box3().setFromObject(this.controlSquare);
    const collisionBox1 = new THREE.Box3().setFromObject(this.collisionSquare1);
    const collisionBox2 = new THREE.Box3().setFromObject(this.collisionSquare2);

    return (
      controlBox.intersectsBox(collisionBox1) ||
      controlBox.intersectsBox(collisionBox2) ||
      (this.glbObject && controlBox.intersectsBox(new THREE.Box3().setFromObject(this.glbObject)))
    );
  }

  private onWindowResize() {
    this.camera.aspect = window.innerWidth / window.innerHeight;
    this.camera.updateProjectionMatrix();
    this.renderer.setSize(window.innerWidth, window.innerHeight);
  }

  // Keyboard event listener
  @HostListener('document:keydown', ['$event'])
  handleKeyboardEvent(event: KeyboardEvent) {
    const originalPosition = this.controlSquare.position.clone(); // Store original position

    switch (event.code) {
      case 'Numpad8': // Move forward
        this.controlSquare.position.z -= this.moveSpeed;
        break;
      case 'Numpad2': // Move backward
        this.controlSquare.position.z += this.moveSpeed;
        break;
      case 'Numpad4': // Move left
        this.controlSquare.position.x -= this.moveSpeed;
        break;
      case 'Numpad6': // Move right
        this.controlSquare.position.x += this.moveSpeed;
        break;
    }

    // Check for collision after moving
    if (this.checkCollision()) {
      this.controlSquare.position.copy(originalPosition); // Revert to original position if collision detected
    }
  }
}