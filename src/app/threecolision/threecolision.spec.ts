import { ComponentFixture, TestBed } from '@angular/core/testing';

import { Threecolision } from './threecolision';

describe('Threecolision', () => {
  let component: Threecolision;
  let fixture: ComponentFixture<Threecolision>;

  beforeEach(async () => {
    await TestBed.configureTestingModule({
      imports: [Threecolision]
    })
    .compileComponents();

    fixture = TestBed.createComponent(Threecolision);
    component = fixture.componentInstance;
    fixture.detectChanges();
  });

  it('should create', () => {
    expect(component).toBeTruthy();
  });
});
